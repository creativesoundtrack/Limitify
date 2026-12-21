// Limitify by Creative Audio Tools - offline licence (signed serial number) and 7-day trial.
//
// * A serial is a payload (product, type, issue day, expiry day, buyer name) + an Ed25519 signature, written in base32.
//   The plug-in only contains the PUBLIC key (LicensePublicKey.h); the private key stays with the author (Tools/license/keygen.py).
//   Verification is local: no internet, no dongle. Typing/pasting a valid serial activates the plug-in at once.
// * No serial: 7-day trial counted from the first start (stored in the user's application data folder, with a clock-rollback guard).
// * Not licensed (trial over / serial expired): the plug-in outputs SILENCE.
// * ONLINE KEYS (optional, LicenseServer.h): a short key "LMFY-XXXXX-XXXXX-XXXXX-XXXXX" is exchanged with the licence server
//   (Supabase Edge Function) for a signed TOKEN bound to this computer and valid for a few days. The plug-in re-checks about once a day
//   in a background thread and keeps working offline until the token runs out. Revoked / cancelled / expired on the server = muted.
//   The token is signed with the SAME Ed25519 key pair as the offline serials; network errors never switch anybody off.
// * All checks run on the message thread; the audio thread only reads one atomic flag.
#pragma once

#include "Ed25519.h"
#include "../LicensePublicKey.h"
// LicensePublicKey.h / LicenseServer.h copied from another Creative Audio Tools plug-in may declare their constants in that
// plug-in's namespace (ssr::lic, mc::lic, lmf::lic): all of them are accepted, no edit needed.
namespace ssr::lic {}
namespace mc::lic {}
namespace lmf::lic { using namespace ::ssr::lic; using namespace ::mc::lic; }
#include "../LicenseServer.h"
#include <juce_events/juce_events.h>
#include <juce_core/juce_core.h>
#include <atomic>
#include <thread>
#include <memory>
#include <vector>
#include <functional>

#ifndef LMF_LICENSING
 #define LMF_LICENSING 1
#endif

namespace lmf::lic
{
inline constexpr int kProduct = 4;          // Limitify (shared licence server: 1 = Scoring Stage Reverb, 2 = Mastering Console, 3 = Mixing Console, 4 = this one)
#define LMF_LIC_PREFIX "LMFY"                 // prefix of manual licence keys / offline serials of THIS plug-in; the server uses "P<n>" for products without a known prefix
inline constexpr int kTrialDays = 7;
inline constexpr int kEpochOffsetDays = 18262;   // days from 1970-01-01 to 2020-01-01 (serial day numbers start in 2020)

enum class Kind { Trial, TrialEnded, Licensed, LicenseExpired, CheckRequired };

struct Serial
{
    int type = 0;            // 0 permanent, 1 annual, 2 monthly, 3 other (informational)
    int issuedDay = 0;       // days since 2020-01-01
    int expiryDay = 0;       // days since 2020-01-01, 0 = never
    juce::String name;
};

struct Status
{
    Kind kind = Kind::Trial;
    int daysLeft = kTrialDays;   // trial days left, or days until the licence expires (-1 = never)
    juce::String name;
    bool devKey = kIsDevKey;
    bool online = false;         // licence comes from an online key (token) rather than an offline serial
    int tokenIssuedDay = 0;      // online: day (since 2020-01-01) of the last successful server contact
    int nowDay = 0;              // 'today' as the plug-in sees it (clock-rollback guard applied), days since 2020-01-01
    bool allowed() const { return kind == Kind::Trial || kind == Kind::Licensed; }

    juce::String shortText() const
    {
        switch (kind)
        {
            case Kind::Trial:          return "TRIAL - " + juce::String (daysLeft) + (daysLeft == 1 ? " DAY LEFT" : " DAYS LEFT");
            case Kind::Licensed:       return daysLeft < 0 ? "LICENSED" : "LICENSED - " + juce::String (daysLeft) + "d LEFT";
            case Kind::TrialEnded:     return "TRIAL ENDED - MUTED";
            case Kind::LicenseExpired: return "LICENCE EXPIRED - MUTED";
            case Kind::CheckRequired:  return "LICENCE NOT VERIFIED - MUTED";
        }
        return {};
    }
};

// ---- serial text <-> bytes --------------------------------------------------------------------------------
inline const char* const kAlphabet = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";

inline juce::String encodeSerial (const std::vector<uint8_t>& bytes)
{
    juce::String s;
    uint32_t acc = 0; int bits = 0; int n = 0;
    for (auto b : bytes)
    {
        acc = (acc << 8) | b; bits += 8;
        while (bits >= 5) { s << juce::String::charToString ((juce::juce_wchar) kAlphabet[(acc >> (bits - 5)) & 31]); bits -= 5; if (++n % 5 == 0) s << "-"; }
        acc &= (1u << bits) - 1u;
    }
    if (bits > 0) s << juce::String::charToString ((juce::juce_wchar) kAlphabet[(acc << (5 - bits)) & 31]);
    return LMF_LIC_PREFIX "-" + s.trimCharactersAtEnd ("-");
}

inline bool decodeSerial (juce::String text, std::vector<uint8_t>& out)
{
    // tolerate spaces, line breaks, dashes and lower case (copy/paste from e-mails). The data always starts with "AE" (format byte 1),
    // so a leading "LMFY" can only be the prefix.
    text = text.toUpperCase().removeCharacters (" \t\r\n-");
    if (text.startsWith (LMF_LIC_PREFIX)) text = text.substring ((int) std::strlen (LMF_LIC_PREFIX));
    out.clear();
    uint32_t acc = 0; int bits = 0;
    for (auto c : text)
    {
        const char* p = c < 128 ? std::strchr (kAlphabet, (int) c) : nullptr;
        if (p == nullptr || *p == 0) return false;
        acc = (acc << 5) | (uint32_t) (p - kAlphabet); bits += 5;
        if (bits >= 8) { out.push_back ((uint8_t) ((acc >> (bits - 8)) & 0xff)); bits -= 8; acc &= (1u << bits) - 1u; }
    }
    return ! out.empty();
}

// true when the text is a correctly signed serial for this product
inline bool verifySerial (const juce::String& text, Serial& s)
{
    std::vector<uint8_t> b;
    if (! decodeSerial (text, b) || b.size() < 12 + 64)
        return false;
    const size_t nameLen = b[11];
    const size_t payloadLen = 12 + nameLen;
    if (b.size() < payloadLen + 64 || b.size() > payloadLen + 64 + 1)   // +1: padding byte tolerance of the base32 tail
        return false;
    if (b[0] != 1 || b[1] != kProduct)
        return false;
    if (! Ed25519::verify (kPublicKey, b.data(), payloadLen, b.data() + payloadLen))
        return false;
    auto u32 = [&] (size_t o) { return (int) ((uint32_t) b[o] | ((uint32_t) b[o + 1] << 8) | ((uint32_t) b[o + 2] << 16) | ((uint32_t) b[o + 3] << 24)); };
    s.type = b[2]; s.issuedDay = u32 (3); s.expiryDay = u32 (7);
    s.name = juce::String::fromUTF8 ((const char*) b.data() + 12, (int) nameLen);
    return true;
}

// ---- storage -----------------------------------------------------------------------------------------------
inline int todayNumber() { return (int) (juce::Time::getCurrentTime().toMilliseconds() / 86400000LL); }   // days since 1970-01-01 (UTC)

class Store
{
public:
    static juce::File userDir()   { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Creative Audio Tools").getChildFile ("Limitify"); }
    static juce::File commonDir() { return juce::File::getSpecialLocation (juce::File::commonApplicationDataDirectory).getChildFile ("Creative Audio Tools").getChildFile ("Limitify"); }

    static juce::String readKey()
    {
        for (auto d : { userDir(), commonDir() })
        {
            auto t = d.getChildFile ("license.key").loadFileAsString().trim();
            if (t.isNotEmpty()) return t;
        }
        return {};
    }
    static void writeKey (const juce::String& text)
    {
        for (auto d : { userDir(), commonDir() })
            if (d.createDirectory().wasOk()) d.getChildFile ("license.key").replaceWithText (text);
    }
    static void removeKey() { for (auto d : { userDir(), commonDir() }) d.getChildFile ("license.key").deleteFile(); }

    // online licence token (signed by the server, bound to this computer)
    static juce::String readToken()
    {
        for (auto d : { userDir(), commonDir() })
        {
            auto t = d.getChildFile ("license.token").loadFileAsString().trim();
            if (t.isNotEmpty()) return t;
        }
        return {};
    }
    static void writeToken (const juce::String& text)
    {
        for (auto d : { userDir(), commonDir() })
            if (d.createDirectory().wasOk()) d.getChildFile ("license.token").replaceWithText (text);
    }
    static void removeToken() { for (auto d : { userDir(), commonDir() }) d.getChildFile ("license.token").deleteFile(); }

    struct Trial { bool tampered = false; int start = 0; int seen = 0; };

    // trial record = first start day + latest day seen, with a keyed checksum; the earliest valid record of the two folders counts
    static Trial loadTrial (int today)
    {
        Trial r; bool any = false;
        for (auto d : { userDir(), commonDir() })
        {
            auto f = d.getChildFile ("state.dat");
            if (! f.existsAsFile()) continue;
            int st = 0, se = 0; juce::String chk;
            for (auto& line : juce::StringArray::fromLines (f.loadFileAsString()))
            {
                if (line.startsWith ("start=")) st = line.substring (6).getIntValue();
                else if (line.startsWith ("seen=")) se = line.substring (5).getIntValue();
                else if (line.startsWith ("chk=")) chk = line.substring (4).trim();
            }
            if (chk != checksum (st, se) || st <= 0) { r.tampered = true; continue; }
            if (! any || st < r.start) r.start = st;
            r.seen = std::max (r.seen, se);
            any = true;
        }
        if (! any && ! r.tampered) { r.start = today; r.seen = today; saveTrial (r); }
        return r;
    }
    static void saveTrial (const Trial& t)
    {
        const juce::String text = "start=" + juce::String (t.start) + "\nseen=" + juce::String (t.seen) + "\nchk=" + checksum (t.start, t.seen) + "\n";
        for (auto d : { userDir(), commonDir() })
            if (d.createDirectory().wasOk()) d.getChildFile ("state.dat").replaceWithText (text);
    }

private:
    static juce::String checksum (int start, int seen)
    {
        const juce::String m = "LMFY-trial:" + juce::String (start) + ":" + juce::String (seen) + ":cs";
        Sha512 h; h.update ((const uint8_t*) m.toRawUTF8(), (size_t) m.getNumBytesAsUTF8());
        const auto d = h.finish();
        return juce::String::toHexString (d.data(), 12, 0);
    }
};

// ---- online licence: token, machine id, server call ---------------------------------------------------------------
// token = payload [2, product, type, issuedDay u32le, validUntilDay u32le, expiryDay u32le, machine[16], nameLen, name...] + Ed25519 signature, base64
struct Token
{
    int type = 0, issuedDay = 0, validUntilDay = 0, expiryDay = 0;   // days since 2020-01-01; expiryDay 0 = never
    uint8_t machine[16] {};
    juce::String name;
};

inline bool verifyToken (const juce::String& b64, Token& t)
{
    juce::MemoryOutputStream mo;
    if (b64.trim().isEmpty() || ! juce::Base64::convertFromBase64 (mo, b64.trim()))
        return false;
    const auto* b = static_cast<const uint8_t*> (mo.getData());
    const size_t n = mo.getDataSize();
    if (n < 32 + 64) return false;
    const size_t payloadLen = 32 + (size_t) b[31];
    if (n != payloadLen + 64 || b[0] != 2 || b[1] != kProduct) return false;
    if (! Ed25519::verify (kPublicKey, b, payloadLen, b + payloadLen)) return false;
    auto u32 = [&] (size_t o) { return (int) ((uint32_t) b[o] | ((uint32_t) b[o + 1] << 8) | ((uint32_t) b[o + 2] << 16) | ((uint32_t) b[o + 3] << 24)); };
    t.type = b[2]; t.issuedDay = u32 (3); t.validUntilDay = u32 (7); t.expiryDay = u32 (11);
    std::memcpy (t.machine, b + 15, 16);
    t.name = juce::String::fromUTF8 ((const char*) b + 32, (int) b[31]);
    return true;
}

// Online keys: either a manual "LMFY-XXXXX-XXXXX-XXXXX-XXXXX" licence (canonicalised) or the licence key generated by Payhip
// (no documented format: any 6..100 printable characters without spaces, kept exactly as typed, apart from surrounding blanks).
// Offline serials are far longer (about 125 characters), so the two kinds can never be confused. Returns the text to send/store.
inline bool looksLikeOnlineKey (const juce::String& text, juce::String* canonical = nullptr)
{
    auto raw = text.trim();
    auto t = raw.toUpperCase().removeCharacters (" \t\r\n-");
    const bool hasPrefix = t.startsWith (LMF_LIC_PREFIX);
    if (hasPrefix) t = t.substring ((int) std::strlen (LMF_LIC_PREFIX));
    // The bare-20-characters shorthand is only for OUR offline serials: it needs the explicit "LMFY" prefix.
    // Without it, a key that happens to use the same alphabet (Payhip's own keys often do) must go to Payhip, never be
    // mistaken for one of our manual serials.
    if (hasPrefix && t.length() == 20)
    {
        bool all = true;
        for (auto c : t) { const char* p = c < 128 ? std::strchr (kAlphabet, (int) c) : nullptr; if (p == nullptr || *p == 0) { all = false; break; } }
        if (all)
        {
            if (canonical != nullptr)
                *canonical = LMF_LIC_PREFIX "-" + t.substring (0, 5) + "-" + t.substring (5, 10) + "-" + t.substring (10, 15) + "-" + t.substring (15, 20);
            return true;
        }
    }
    if (raw.length() < 6 || raw.length() > 100) return false;
    for (auto c : raw) if (c < 0x21 || c > 0x7e) return false;
    if (canonical != nullptr) *canonical = raw;
    return true;
}

inline bool serverConfigured (const juce::String& url) { return url.trim().isNotEmpty(); }

// Stable per-computer id: a random/hardware-derived id remembered on disk (so a changing network card does not use up an activation slot).
inline juce::String& machineIdOverride() { static juce::String s; return s; }     // tests only
inline juce::String machineId()
{
    if (machineIdOverride().isNotEmpty()) return machineIdOverride();
    static const juce::String id = []
    {
        for (auto d : { Store::userDir(), Store::commonDir() })
        {
            auto t = d.getChildFile ("machine.id").loadFileAsString().trim();
            if (t.length() == 32 && t.containsOnly ("0123456789abcdef")) return t;
        }
        juce::String raw = juce::SystemStats::getUniqueDeviceID();
        if (raw.isEmpty()) raw = juce::Uuid().toString();
        const juce::String m = "LMFY-machine:" + raw;
        Sha512 h; h.update ((const uint8_t*) m.toRawUTF8(), (size_t) m.getNumBytesAsUTF8());
        const auto dg = h.finish();
        const auto hex = juce::String::toHexString (dg.data(), 16, 0);
        for (auto d : { Store::userDir(), Store::commonDir() })
            if (d.createDirectory().wasOk()) d.getChildFile ("machine.id").replaceWithText (hex);
        return hex;
    }();
    return id;
}

inline bool tokenIsForThisMachine (const Token& t)
{
    return juce::String::toHexString (t.machine, 16, 0) == machineId();
}

struct Reply
{
    bool reached = false;     // got a well-formed answer from OUR server (anything else = unreachable: nothing changes locally)
    bool ok = false;
    juce::String error, token;
    int httpStatus = 0;       // 0 = no connection; otherwise the HTTP status of a non-usable answer (e.g. 500 = server misconfigured)
};

// Blocking: call from a background thread only.
inline Reply callServer (const juce::String& baseUrl, const char* action, const juce::String& key)
{
    Reply r;
    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("action", action);
    if (key.isNotEmpty())   o->setProperty ("key", key);
    o->setProperty ("machine", machineId());
    o->setProperty ("product", kProduct);
#ifdef JucePlugin_VersionString
    o->setProperty ("app", JucePlugin_VersionString);
#endif
    const auto url = juce::URL (baseUrl.trim().trimCharactersAtEnd ("/") + "/license").withPOSTData (juce::JSON::toString (juce::var (o.get()), true));
    int status = 0;
    auto in = url.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
                                         .withExtraHeaders ("Content-Type: application/json\r\n")
                                         .withConnectionTimeoutMs (6000)
                                         .withStatusCode (&status)
                                         .withNumRedirectsToFollow (0)
                                         .withHttpRequestCmd ("POST"));
    r.httpStatus = in == nullptr ? 0 : status;
    if (in == nullptr || status != 200)
        return r;
    const auto v = juce::JSON::parse (in->readEntireStreamAsString());
    if (! v.isObject() || ! v.hasProperty ("ok"))
        return r;
    r.reached = true;
    r.ok = (bool) v["ok"];
    r.error = v["error"].toString();
    r.token = v["token"].toString();
    return r;
}

inline juce::String serverMessage (const juce::String& error)
{
    if (error == "invalid_key")       return "This licence key is not valid. Check that it was copied completely (it is in your Payhip purchase e-mail).";
    if (error == "revoked")           return "This licence has been disabled (for example after a refund). Please contact Creative Audio Tools.";
    if (error == "cancelled")         return "This licence is not active. Please contact Creative Audio Tools.";
    if (error == "expired")           return "This licence has expired. Please contact Creative Audio Tools.";
    if (error == "too_many_machines") return "This key is already used on the maximum number of computers. Press 'Sign out' on another computer to free a place.";
    if (error == "not_configured")    return "The licence server is not fully set up yet. Please contact Creative Audio Tools.";
    return "The licence server refused the request (" + error + ").";
}

// ---- evaluation ---------------------------------------------------------------------------------------------
inline Status evaluate()
{
    Status st;
    const int today = todayNumber();
    // clock rollback guard: never earlier than the latest day seen
    auto trial = Store::loadTrial (today);
    const int now = std::max (today, trial.seen);
    st.nowDay = now - kEpochOffsetDays;

    Serial s;
    const auto key = Store::readKey();
    if (key.isNotEmpty() && verifySerial (key, s))
    {
        st.name = s.name;
        const int nowSerial = now - kEpochOffsetDays;
        if (s.expiryDay == 0) { st.kind = Kind::Licensed; st.daysLeft = -1; }
        else if (nowSerial <= s.expiryDay) { st.kind = Kind::Licensed; st.daysLeft = s.expiryDay - nowSerial; }
        else { st.kind = Kind::LicenseExpired; st.daysLeft = 0; }
    }
    else if (key.isNotEmpty() && looksLikeOnlineKey (key))
    {
        st.online = true; st.kind = Kind::CheckRequired; st.daysLeft = 0;
        Token t;
        if (verifyToken (Store::readToken(), t) && tokenIsForThisMachine (t))
        {
            const int nowSerial = now - kEpochOffsetDays;
            st.name = t.name; st.tokenIssuedDay = t.issuedDay;
            if (nowSerial <= t.validUntilDay)                         { st.kind = Kind::Licensed; st.daysLeft = t.expiryDay == 0 ? -1 : std::max (0, t.expiryDay - nowSerial); }
            else if (t.expiryDay != 0 && nowSerial > t.expiryDay)    { st.kind = Kind::LicenseExpired; }
            // else: the offline period is over -> CheckRequired until the server confirms again
        }
    }
    else if (trial.tampered && trial.start == 0)
    {
        st.kind = Kind::TrialEnded; st.daysLeft = 0;
    }
    else
    {
        st.daysLeft = std::max (0, kTrialDays - (now - trial.start));
        st.kind = st.daysLeft > 0 ? Kind::Trial : Kind::TrialEnded;
    }
    if (trial.start > 0 && now > trial.seen) { trial.seen = now; Store::saveTrial (trial); }
    return st;
}

// Message-thread controller: owns the current status, re-checks it periodically, exposes one atomic flag to the audio thread.
// Online requests run in short-lived background threads (6 s connection timeout); results come back through the message thread.
class Controller : private juce::Timer
{
public:
    Controller() { refresh(); startTimer (30 * 1000); }
    ~Controller() override
    {
        stopTimer();
        *alive = false;
        for (auto& j : jobs) if (j->t.joinable()) j->t.join();     // at most the connection timeout
    }

    bool allowed() const noexcept { return ok.load (std::memory_order_relaxed); }
    Status status() const { return current; }
    juce::String lastServerMessage() const { return serverMsg; }      // why the server last refused (shown in the panel)
    std::function<void()> onChange;
    juce::String serverUrl = kServerUrl;                              // tests may point it at a local server

    void refresh()
    {
#if LMF_LICENSING
        const auto s = evaluate();
#else
        Status s; s.kind = Kind::Licensed; s.daysLeft = -1;
#endif
        const bool changed = s.kind != current.kind || s.daysLeft != current.daysLeft || s.name != current.name;
        current = s;
        ok.store (s.allowed(), std::memory_order_relaxed);
        if (changed && onChange) onChange();
    }

    // returns an empty string on success, otherwise the reason (shown to the user). Offline serials only (instant, no network).
    juce::String activate (const juce::String& text)
    {
        Serial s;
        if (! verifySerial (text, s))
            return "This is not a valid serial number for Limitify. Check that the whole text was pasted.";
        const int nowSerial = std::max (todayNumber(), Store::loadTrial (todayNumber()).seen) - kEpochOffsetDays;
        if (s.expiryDay != 0 && nowSerial > s.expiryDay)
            return "This serial number has expired.";
        Store::writeKey (text.trim());
        Store::removeToken();
        refresh();
        return {};
    }

    // Accepts both kinds of text. Offline serial: answers at once. Online key: asks the server (background thread), then calls done(error or "").
    void submit (const juce::String& text, std::function<void (juce::String)> done)
    {
        Serial s;
        juce::String canon;
        if (verifySerial (text, s)) { done (activate (text)); return; }
        if (! looksLikeOnlineKey (text, &canon)) { done ("This is not a valid key or serial number for Limitify. Check that the whole text was pasted."); return; }
        if (! serverConfigured (serverUrl)) { done ("Online keys are not enabled in this build. Enter an offline serial number."); return; }
        askServer (canon, true, std::move (done));
    }

    // re-verify the stored online key now (panel button "Check now")
    void checkNow (std::function<void (juce::String)> done)
    {
        const auto key = Store::readKey();
        juce::String canon;
        if (! looksLikeOnlineKey (key, &canon) || ! serverConfigured (serverUrl)) { done ({}); return; }
        askServer (canon, false, std::move (done));
    }

    // daily re-check of an online key (only one instance at a time does it: the others read the shared token file)
    void checkIfDue()
    {
#if LMF_LICENSING
        if (! serverConfigured (serverUrl) || ! current.online || netBusy().load()) return;
        const bool freshToday = current.kind == Kind::Licensed && current.tokenIssuedDay >= current.nowDay;
        if (freshToday) return;
        const int64_t since = juce::Time::currentTimeMillis() - lastAttemptMs().load();
        if (since < (current.kind == Kind::Licensed ? 15 * 60 * 1000 : 5 * 60 * 1000)) return;     // retry gently when offline
        juce::String canon;
        if (looksLikeOnlineKey (Store::readKey(), &canon))
            askServer (canon, false, nullptr);
#endif
    }
    static void testResetThrottle() { lastAttemptMs().store (0); }

    void deactivate()
    {
        const auto key = Store::readKey();
        juce::String canon;
        if (looksLikeOnlineKey (key, &canon) && serverConfigured (serverUrl))      // free this computer's place on the server (best effort)
        {
            const auto url = serverUrl;
            runAsync ([url, canon] { return callServer (url, "deactivate", canon); }, [] (Reply) {});
        }
        Store::removeKey(); Store::removeToken(); serverMsg = {};
        refresh();
    }

private:
    static std::atomic<bool>& netBusy() { static std::atomic<bool> b { false }; return b; }
    static std::atomic<int64_t>& lastAttemptMs() { static std::atomic<int64_t> t { 0 }; return t; }

    struct Job { std::thread t; std::shared_ptr<std::atomic<bool>> fin = std::make_shared<std::atomic<bool>> (false); };

    template <typename Work, typename Done>
    void runAsync (Work work, Done done)
    {
        for (size_t i = jobs.size(); i-- > 0;)
            if (jobs[i]->fin->load()) { jobs[i]->t.join(); jobs.erase (jobs.begin() + (std::ptrdiff_t) i); }
        auto job = std::make_unique<Job>();
        auto fin = job->fin; auto aliveFlag = alive;
        job->t = std::thread ([=]
        {
            const auto r = work();
            juce::MessageManager::callAsync ([aliveFlag, done, r] { if (*aliveFlag) done (r); });
            fin->store (true);
        });
        jobs.push_back (std::move (job));
    }

    // isActivation: the user typed a NEW key. A refusal then only shows a message and never touches an existing licence on disk.
    // Otherwise (daily check / "Check now") a refusal by the server switches the stored licence off. `done` (if any) gets the message to show.
    void askServer (const juce::String& canon, bool isActivation, std::function<void (juce::String)> done)
    {
        if (netBusy().exchange (true))
        {
            if (done) done ("Another licence check is running. Please try again in a few seconds.");
            return;
        }
        lastAttemptMs() = juce::Time::currentTimeMillis();
        const auto url = serverUrl;
        // the "busy" flag is released when the last copy of the callback is destroyed (also if the plug-in is closed meanwhile)
        const std::shared_ptr<void> guard (nullptr, [] (void*) { netBusy().store (false); });
        runAsync ([url, canon] { return callServer (url, "activate", canon); },
                  [this, canon, isActivation, done, guard] (Reply r)
                  {
                      juce::String err;
                      if (! r.reached)
                      {
                          if (done) err = r.httpStatus >= 400 ? "The licence server answered with an error (HTTP " + juce::String (r.httpStatus) + "). It is probably not set up correctly yet: open the server URL in a browser to see what is missing."
                                                    : "Could not reach the licence server. Check your internet connection and try again.";
                      }
                      else if (! r.ok)
                      {
                          err = serverMessage (r.error);
                          if (! isActivation)
                          {
                              serverMsg = err;
                              Store::removeToken();
                              if (r.error == "invalid_key" || r.error == "revoked") Store::removeKey();   // the key is dead; for expired/cancelled keep it: renewal reactivates it
                          }
                      }
                      else
                      {
                          Token t;
                          if (verifyToken (r.token, t) && tokenIsForThisMachine (t))
                          {
                              Store::writeKey (canon);
                              Store::writeToken (r.token);
                              serverMsg = {};
                          }
                          else err = "The server's answer could not be verified (wrong licence key pair?).";
                      }
                      refresh();
                      if (done) done (err);
                  });
    }

    void timerCallback() override { refresh(); checkIfDue(); }

    Status current;
    std::atomic<bool> ok { true };
    juce::String serverMsg;
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
    std::vector<std::unique_ptr<Job>> jobs;
};
} // namespace lmf::lic

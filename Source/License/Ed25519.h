// Limitify by Creative Audio Tools - Ed25519 signature verification (RFC 8032), verify only.
// Small, dependency-free (JUCE BigInteger + an own SHA-512). Used once when a serial is entered / the plug-in starts: speed is irrelevant.
// Tested against signatures made by Python's `cryptography` (see Tools/snapshot.cpp --license-test).
#pragma once

#include <juce_core/juce_core.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>

namespace lmf::lic
{
// ---- SHA-512 ----------------------------------------------------------------------------------------------
class Sha512
{
public:
    Sha512() { reset(); }
    void reset() { h = {     0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL, 0x3c6ef372fe94f82bULL, 0xa54ff53a5f1d36f1ULL,
        0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL, 0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL }; len = 0; fill = 0; }
    void update (const uint8_t* d, size_t n)
    {
        len += n;
        while (n > 0)
        {
            const size_t k = std::min (n, (size_t) 128 - fill);
            std::memcpy (buf + fill, d, k);
            fill += k; d += k; n -= k;
            if (fill == 128) { block (buf); fill = 0; }
        }
    }
    std::array<uint8_t, 64> finish()
    {
        const uint64_t bits = (uint64_t) len * 8;
        const uint64_t total = len;
        uint8_t pad = 0x80;
        update (&pad, 1);
        pad = 0;
        while (fill != 112) update (&pad, 1);
        uint8_t l[16] = {};
        for (int i = 0; i < 8; ++i) l[15 - i] = (uint8_t) (bits >> (8 * i));
        update (l, 16);
        (void) total;
        std::array<uint8_t, 64> out {};
        for (int i = 0; i < 8; ++i)
            for (int j = 0; j < 8; ++j) out[(size_t) (i * 8 + j)] = (uint8_t) (h[(size_t) i] >> (56 - 8 * j));
        return out;
    }

private:
    static uint64_t ror (uint64_t x, int n) { return (x >> n) | (x << (64 - n)); }
    void block (const uint8_t* p)
    {
        static const uint64_t K[80] = {
        0x428a2f98d728ae22ULL, 0x7137449123ef65cdULL, 0xb5c0fbcfec4d3b2fULL, 0xe9b5dba58189dbbcULL,
    0x3956c25bf348b538ULL, 0x59f111f1b605d019ULL, 0x923f82a4af194f9bULL, 0xab1c5ed5da6d8118ULL,
    0xd807aa98a3030242ULL, 0x12835b0145706fbeULL, 0x243185be4ee4b28cULL, 0x550c7dc3d5ffb4e2ULL,
    0x72be5d74f27b896fULL, 0x80deb1fe3b1696b1ULL, 0x9bdc06a725c71235ULL, 0xc19bf174cf692694ULL,
    0xe49b69c19ef14ad2ULL, 0xefbe4786384f25e3ULL, 0x0fc19dc68b8cd5b5ULL, 0x240ca1cc77ac9c65ULL,
    0x2de92c6f592b0275ULL, 0x4a7484aa6ea6e483ULL, 0x5cb0a9dcbd41fbd4ULL, 0x76f988da831153b5ULL,
    0x983e5152ee66dfabULL, 0xa831c66d2db43210ULL, 0xb00327c898fb213fULL, 0xbf597fc7beef0ee4ULL,
    0xc6e00bf33da88fc2ULL, 0xd5a79147930aa725ULL, 0x06ca6351e003826fULL, 0x142929670a0e6e70ULL,
    0x27b70a8546d22ffcULL, 0x2e1b21385c26c926ULL, 0x4d2c6dfc5ac42aedULL, 0x53380d139d95b3dfULL,
    0x650a73548baf63deULL, 0x766a0abb3c77b2a8ULL, 0x81c2c92e47edaee6ULL, 0x92722c851482353bULL,
    0xa2bfe8a14cf10364ULL, 0xa81a664bbc423001ULL, 0xc24b8b70d0f89791ULL, 0xc76c51a30654be30ULL,
    0xd192e819d6ef5218ULL, 0xd69906245565a910ULL, 0xf40e35855771202aULL, 0x106aa07032bbd1b8ULL,
    0x19a4c116b8d2d0c8ULL, 0x1e376c085141ab53ULL, 0x2748774cdf8eeb99ULL, 0x34b0bcb5e19b48a8ULL,
    0x391c0cb3c5c95a63ULL, 0x4ed8aa4ae3418acbULL, 0x5b9cca4f7763e373ULL, 0x682e6ff3d6b2b8a3ULL,
    0x748f82ee5defb2fcULL, 0x78a5636f43172f60ULL, 0x84c87814a1f0ab72ULL, 0x8cc702081a6439ecULL,
    0x90befffa23631e28ULL, 0xa4506cebde82bde9ULL, 0xbef9a3f7b2c67915ULL, 0xc67178f2e372532bULL,
    0xca273eceea26619cULL, 0xd186b8c721c0c207ULL, 0xeada7dd6cde0eb1eULL, 0xf57d4f7fee6ed178ULL,
    0x06f067aa72176fbaULL, 0x0a637dc5a2c898a6ULL, 0x113f9804bef90daeULL, 0x1b710b35131c471bULL,
    0x28db77f523047d84ULL, 0x32caab7b40c72493ULL, 0x3c9ebe0a15c9bebcULL, 0x431d67c49c100d4cULL,
    0x4cc5d4becb3e42b6ULL, 0x597f299cfc657e2aULL, 0x5fcb6fab3ad6faecULL, 0x6c44198c4a475817ULL };
        uint64_t w[80];
        for (int i = 0; i < 16; ++i) { w[i] = 0; for (int j = 0; j < 8; ++j) w[i] = (w[i] << 8) | p[i * 8 + j]; }
        for (int i = 16; i < 80; ++i)
        {
            const uint64_t s0 = ror (w[i - 15], 1) ^ ror (w[i - 15], 8) ^ (w[i - 15] >> 7);
            const uint64_t s1 = ror (w[i - 2], 19) ^ ror (w[i - 2], 61) ^ (w[i - 2] >> 6);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint64_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 80; ++i)
        {
            const uint64_t S1 = ror (e, 14) ^ ror (e, 18) ^ ror (e, 41), ch = (e & f) ^ (~e & g);
            const uint64_t t1 = hh + S1 + ch + K[i] + w[i];
            const uint64_t S0 = ror (a, 28) ^ ror (a, 34) ^ ror (a, 39), mj = (a & b) ^ (a & c) ^ (b & c);
            const uint64_t t2 = S0 + mj;
            hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }
    std::array<uint64_t, 8> h {};
    uint8_t buf[128] {};
    size_t fill = 0;
    uint64_t len = 0;
};

// ---- Ed25519 ----------------------------------------------------------------------------------------------
class Ed25519
{
public:
    // true when `sig` (64 bytes) is a valid Ed25519 signature of msg under the 32-byte public key.
    static bool verify (const uint8_t* pub, const uint8_t* msg, size_t msgLen, const uint8_t* sig)
    {
        const Consts& k = consts();
        const Big s = fromLE (sig + 32, 32);
        if (s >= k.L)
            return false;
        Point A, R;
        if (! decompress (pub, A) || ! decompress (sig, R))
            return false;
        Sha512 sh;
        sh.update (sig, 32); sh.update (pub, 32); sh.update (msg, msgLen);
        const auto dig = sh.finish();
        const Big hh = fromLE (dig.data(), 64) % k.L;
        const Point left = mul (k.B, s);
        const Point right = add (R, mul (A, hh));
        std::array<uint8_t, 32> e1, e2;
        encode (left, e1);
        encode (right, e2);
        return e1 == e2;
    }

private:
    using Big = juce::BigInteger;
    struct Point { Big X, Y, Z, T; };
    struct Consts { Big p, d, d2, sqrtm1, L; Point B; };

    static Big fromLE (const uint8_t* b, size_t n)
    {
        Big r;
        for (size_t i = 0; i < n; ++i)
            for (int j = 0; j < 8; ++j)
                if ((b[i] >> j) & 1) r.setBit ((int) (i * 8) + j);
        return r;
    }
    static const Big& P() { static const Big p = (Big (1) << 255) - Big (19); return p; }
    static Big mulmod (const Big& a, const Big& b) { return (a * b) % P(); }
    static Big addmod (const Big& a, const Big& b) { return (a + b) % P(); }
    static Big submod (const Big& a, const Big& b) { return (a + P() - b) % P(); }
    static Big powmod (const Big& a, const Big& e) { Big r (a); r.exponentModulo (e, P()); return r; }
    static Big inv (const Big& a) { return powmod (a, P() - Big (2)); }

    static Point add (const Point& p, const Point& q)
    {
        const Consts& k = consts();
        const Big A = mulmod (submod (p.Y, p.X), submod (q.Y, q.X));
        const Big B = mulmod (addmod (p.Y, p.X), addmod (q.Y, q.X));
        const Big C = mulmod (mulmod (p.T, k.d2), q.T);
        const Big D = mulmod (mulmod (p.Z, Big (2)), q.Z);
        const Big E = submod (B, A), F = submod (D, C), G = addmod (D, C), H = addmod (B, A);
        return { mulmod (E, F), mulmod (G, H), mulmod (F, G), mulmod (E, H) };
    }
    static Point mul (const Point& p, const Big& s)
    {
        Point r { Big (0), Big (1), Big (1), Big (0) };
        for (int i = s.getHighestBit(); i >= 0; --i)
        {
            r = add (r, r);
            if (s[i]) r = add (r, p);
        }
        return r;
    }
    static void encode (const Point& p, std::array<uint8_t, 32>& out)
    {
        const Big zi = inv (p.Z);
        const Big x = mulmod (p.X, zi), y = mulmod (p.Y, zi);
        out.fill (0);
        for (int i = 0; i < 255; ++i)
            if (y[i]) out[(size_t) (i / 8)] |= (uint8_t) (1 << (i % 8));
        if (x[0]) out[31] |= 0x80;
    }
    static bool decompress (const uint8_t* b, Point& out)
    {
        const Big d = dConst();
        uint8_t t[32]; std::memcpy (t, b, 32);
        const bool sign = (t[31] & 0x80) != 0;
        t[31] &= 0x7f;
        const Big y = fromLE (t, 32);
        if (y >= P()) return false;
        const Big y2 = mulmod (y, y);
        const Big u = submod (y2, Big (1)), v = addmod (mulmod (d, y2), Big (1));
        const Big v3 = mulmod (mulmod (v, v), v), v7 = mulmod (mulmod (v3, v3), v);
        Big x = mulmod (mulmod (u, v3), powmod (mulmod (u, v7), (P() - Big (5)) / Big (8)));
        const Big vx2 = mulmod (v, mulmod (x, x));
        if (vx2 == u) {}
        else if (vx2 == submod (Big (0), u)) x = mulmod (x, sqrtM1());
        else return false;
        if (x.isZero() && sign) return false;
        if (x[0] != sign) x = submod (Big (0), x);
        out = { x, y, Big (1), mulmod (x, y) };
        return true;
    }
    static const Big& dConst() { static const Big d = mulmod (P() - Big (121665), inv (Big (121666))); return d; }
    static const Big& sqrtM1() { static const Big s = powmod (Big (2), (P() - Big (1)) / Big (4)); return s; }
    static const Consts& consts()
    {
        static const Consts c = [] {
            Consts k;
            k.p = P();
            Big L; L.parseString ("27742317777372353535851937790883648493", 10); L.setBit (252); k.L = L;
            k.d = dConst();
            k.d2 = mulmod (k.d, Big (2));
            k.sqrtm1 = sqrtM1();
            const Big y = mulmod (Big (4), inv (Big (5)));   // base point: y = 4/5, x even
            std::array<uint8_t, 32> enc {};
            for (int i = 0; i < 255; ++i) if (y[i]) enc[(size_t) (i / 8)] |= (uint8_t) (1 << (i % 8));
            decompress (enc.data(), k.B);
            return k;
        }();
        return c;
    }
};
} // namespace lmf::lic

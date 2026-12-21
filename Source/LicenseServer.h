// Limitify - licence server address (Supabase Edge Function shared by all Creative Audio Tools plug-ins).
// Leave it EMPTY to disable online keys: the plug-in then accepts only the offline signed serial numbers.
#pragma once

namespace lmf::lic
{
inline constexpr const char* kServerUrl = "https://vpcsrunejjbholsdhatr.supabase.co/functions/v1";   // shared server (product 4 = Limitify -> secret PAYHIP_SECRET_4)

// Your Payhip product page for Limitify (e.g. "https://payhip.com/b/XXXXX"). Empty = no "Buy a licence" button in the licence panel.
inline constexpr const char* kBuyUrl = "https://creativeaudiotools.com/b/limitify";
}

// Mixing Console - licence server address (Supabase Edge Function, see docs/SUPABASE.md).
// Leave it EMPTY to disable online keys: the plug-in then accepts only the offline signed serial numbers.
// Example: "https://abcdefghijkl.supabase.co/functions/v1"   (the plug-in appends "/license")
#pragma once

namespace mc::lic
{
inline constexpr const char* kServerUrl = "https://vpcsrunejjbholsdhatr.supabase.co/functions/v1";   // shared server of all Creative Audio Tools plug-ins (product 3 = Mixing Console)

// Your Payhip product page (e.g. "https://payhip.com/b/XXXXX"). Empty = no "Buy a licence" button in the licence panel.
inline constexpr const char* kBuyUrl = "https://creativeaudiotools.com/b/limitify";
}

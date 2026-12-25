// SPDX-License-Identifier: MIT
//
// PrimedGun: the messages vr_hint_text.h puts in the VR controls' words, by string table and place
// in it: the tutorials' hints, the item boxes, the scans, the inventory's
// descriptions and the frozen message. The scan tutorial's three are vr_scan_tutorial.h's, and the
// Rezbit virus's is VrRezbitRebootText's.
//
// Sorted by table and place.

#pragma once

#include <algorithm>
#include <iterator>

#include "vr/vr_hint_text.h"

namespace PortVr::HintText {

inline constexpr Entry kEntries[] = {
    {0x02A429F6, 1, About::Foot}, {0x02A429F6, 2, About::Foot}, {0x0341479A, 2, About::Ball},
    {0x0B9288B8, 2, About::Foot}, {0x0E06A8A6, 0, About::Foot}, {0x117D1D93, 2, About::Foot},
    {0x1AD03B13, 2, About::Foot}, {0x24E4D368, 1, About::Foot}, {0x24E4D368, 2, About::Foot},
    {0x24F60618, 1, About::Foot}, {0x24F60618, 2, About::Foot}, {0x2A0A5C12, 1, About::Foot},
    {0x2A0A5C12, 2, About::Foot}, {0x2C707DE3, 2, About::Ball}, {0x2CBE2842, 1, About::Foot},
    {0x2CBE2842, 2, About::Foot}, {0x30F55C76, 2, About::Foot}, {0x3949317F, 1, About::Foot},
    {0x3949317F, 2, About::Foot}, {0x3C13354F, 1, About::Foot}, {0x3C13354F, 2, About::Foot},
    {0x45EE5E49, 2, About::Foot}, {0x46E6B25F, 2, About::Foot}, {0x4A4BCFB1, 0, About::Ball},
    {0x4C232260, 2, About::Ball}, {0x4D5010E7, 2, About::Ball}, {0x503B11D3, 0, About::Ball},
    {0x5620A94C, 2, About::Foot}, {0x5971B030, 1, About::Foot}, {0x5971B030, 2, About::Foot},
    {0x5D0CCBFF, 2, About::Foot}, {0x61B0EAC1, 2, About::Foot}, {0x66097186, 1, About::Foot},
    {0x66097186, 2, About::Foot}, {0x692212AC, 2, About::Foot}, {0x6A078B22, 16, About::Foot},
    {0x6F54EB13, 0, About::LookAround}, {0x73D54E3A, 2, About::Foot}, {0x788FAD3A, 2, About::Foot},
    {0x7CBDF258, 1, About::Ball}, {0x7CBDF258, 2, About::Foot}, {0x824721D3, 2, About::Foot},
    {0x84EC71D6, 0, About::Foot}, {0x94935799, 0, About::Foot}, {0x94D6ADDD, 2, About::Foot},
    {0x99134CDF, 1, About::Foot}, {0x99134CDF, 2, About::Foot}, {0xA2AC8B2E, 0, About::Foot},
    {0xA3E33417, 1, About::Foot}, {0xA3E33417, 2, About::Foot}, {0xA47783F3, 2, About::Foot},
    {0xA53D269F, 2, About::Ball}, {0xB2E2886A, 1, About::Ball}, {0xB2E2886A, 2, About::Ball},
    {0xB3E3CCE0, 2, About::Foot}, {0xB4590AC3, 7, About::Foot}, {0xB9AE9E55, 1, About::Foot},
    {0xB9AE9E55, 2, About::Foot}, {0xC097C936, 0, About::Ball}, {0xC55A7B03, 0, About::Dash},
    {0xC597D016, 1, About::Ball}, {0xC597D016, 2, About::Foot}, {0xC9CAEDB9, 2, About::Foot},
    {0xD32A8F18, 2, About::Foot}, {0xD35DA3ED, 0, About::Ball}, {0xD6F419EF, 2, About::Foot},
    {0xE0C3265B, 1, About::Foot}, {0xE0C3265B, 2, About::Foot}, {0xE3788434, 1, About::Foot},
    {0xE3788434, 2, About::Foot}, {0xE4A06177, 0, About::Foot}, {0xE4EAD7E1, 0, About::Jump},
    {0xE78E8A07, 1, About::Foot}, {0xE78E8A07, 2, About::Foot}, {0xE7B9F4CA, 1, About::Ball},
    {0xE7B9F4CA, 2, About::Foot}, {0xE9CCD919, 1, About::Ball}, {0xED2E4D57, 2, About::Foot},
    {0xF139412C, 1, About::Map}, {0xF13DE2DE, 1, About::Foot}, {0xF13DE2DE, 2, About::Foot},
    {0xFC3A5398, 1, About::Ball}, {0xFC3A5398, 2, About::Foot},
};

inline constexpr bool Before(const Entry& a, const Entry& b) noexcept {
    return a.table != b.table ? a.table < b.table : a.index < b.index;
}

inline constexpr bool Sorted() noexcept {
    for (size_t i = 1; i < std::size(kEntries); ++i) {
        if (!Before(kEntries[i - 1], kEntries[i])) return false;
    }
    return true;
}
static_assert(Sorted(), "kEntries must be sorted by table and place");

// The message, or null when it is not one of these.
inline const Entry* Find(uint32_t table, int index) noexcept {
    if (index < 0 || index > 0xffff) return nullptr;
    const Entry wanted{table, static_cast<uint16_t>(index), About::Foot};
    const Entry* const found = std::lower_bound(std::begin(kEntries), std::end(kEntries), wanted, Before);
    return found != std::end(kEntries) && !Before(wanted, *found) ? found : nullptr;
}

// Whether a table has any of them.
inline bool HasEntries(uint32_t table) noexcept {
    const Entry* const found = std::lower_bound(std::begin(kEntries), std::end(kEntries), Entry{table, 0, About::Foot}, Before);
    return found != std::end(kEntries) && found->table == table;
}

} // namespace PortVr::HintText

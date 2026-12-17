#pragma once
#include <array>
namespace PortSuitChoices {
inline constexpr std::array<const char*,3> Names={"Varia","Dark","Light"};
inline constexpr std::array<int,3> Native={0,1,2};
inline int Choice(int suit) { return suit>=0 && suit<3 ? suit:0; }
}

#pragma once
namespace engine::physics::rigid {
// The controller integrates some paths in double precision. Derive both
// the centimetre and metre forms from a single authored acceleration.
inline constexpr double gravityCm = 981.;
inline constexpr double gravitySI = gravityCm / 100.;
inline constexpr float gravityCmS2 = float( gravityCm );
inline constexpr float gravityMps2 = float( gravitySI );
} // namespace engine::physics::rigid

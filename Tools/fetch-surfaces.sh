#!/bin/bash
# Optional source maps for Tools/materials.py. Game uses the imported uassets.
set -eu
cd "$(dirname "$0")/.."
mkdir -p Art/Surfaces
grab() {
  local source="$1" prefix="$2" size="$3" role file partial
  for role in diff arm nor_dx; do
    local suffix="$role"
    if [[ "$source" == brown_leather && "$role" == diff ]]; then suffix=albedo; fi
    file="Art/Surfaces/${prefix}_${role}.jpg"
    if [[ ! -s "$file" ]]; then
      partial="${file}.part"
      curl -A "SaintOrra game art session/1" -fsSL --retry 2 --max-time 50 "https://dl.polyhaven.org/file/ph-assets/Textures/jpg/${size}/${source}/${source}_${suffix}_${size}.jpg" -o "$partial"
      mv "$partial" "$file"
    fi
  done
  echo "$source complete"
}
grab cobblestone_floor_09 Street 2k &
grab castle_brick_01 Castle 2k &
grab brick_wall_005 Brick 2k &
grab wood_floor_worn Wood 2k &
wait
grab quatrefoil_jacquard_fabric Cloth 1k &
grab rusty_metal_02 Metal 1k &
grab stone_tiles Slate 2k &
grab brown_leather Hide 1k &
wait
for mat in Street Castle Brick Wood Cloth Metal Slate Hide; do
  for kind in diff arm nor_dx; do test -s Art/Surfaces/"${mat}_${kind}.jpg"; done
done

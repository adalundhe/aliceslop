#!/bin/bash
# Fast asset preflight. Only the two known generated predecessors and a
# missing package are eligible for replacement. Preserve any editor changes.
set -euo pipefail
cd "$(dirname "$0")/.."
asset=AliceSlop/Content/Orra/M_YardHair.uasset
has_motion() {
    python3 -B Tools/nell_hair_shader.py "$asset"
}
if has_motion; then exit 0; fi
if [[ ${1:-} == --check-only ]]; then exit 1; fi
if [[ -e "$asset" ]]; then
    case "$(shasum -a 256 "$asset" | cut -d ' ' -f 1)" in
        b861acad08ebf3757184eb878d409d8a8ef7ff7e7fe8f897b39f00fbd9f47632) ;; # before motion vectors
        a641d17d2f88119091a845eab7413d0ddf4448b6f9ba970f01ef63edfa7b7ada) ;; # inline motion
        *)
            echo "Preserved edited M_YardHair. Check the project shader includes and material graph before regenerating it with ORRA_GROOM_ONLY=1 Tools/materials-mac.sh." >&2
            exit 1
            ;;
    esac
fi
echo "Building Nell's project hair and motion shaders for the Yard."
ORRA_FABRIC_ONLY=0 ORRA_GROOM_ONLY=1 Tools/materials-mac.sh
has_motion || { echo 'Unreal did not save the updated M_YardHair.' >&2; exit 1; }
Tools/check-nell-materials.sh --graphs-only

#!/bin/bash
set -eu
cd "$(dirname "$0")"
# Refuse incomplete Night data before the editor opens a scene.
python3 Tools/check-nell-transfer.py --assets-only
export ORRA_LOG=${ORRA_LOG:-OrraYardPlay}
# The old 4096-page pool dropped shadow pages on Listening and Turn.
# Reserve enough pages for the fine non-Nanite head and its area lights.
# Deformation is part of the previous vertex position on the face and groom.
# Hairs under 0.68 px are widened and dithered over an eight-frame cycle, and
# soft shadows and reflections are sampled per frame. A current-frame weight
# of 0.04 averages several cycles. At 0.18 each glint showed as a sparkle.
# Depth of field gathers at full resolution. At half resolution a 2x2 block
# takes its nearest blur radius with averaged colour, so a bright background
# showed through thin hair unblurred.
exec ./"Play Saint Orra.command" -Yard \
    "-ini:Engine:[SystemSettings]:r.Velocity.EnableVertexDeformation=1" \
    "-ini:Engine:[SystemSettings]:r.Shadow.Virtual.MaxPhysicalPages=${ORRA_SHADOW_PAGES:-8192}" \
    "-ini:Engine:[SystemSettings]:r.Shadow.Virtual.SMRT.RayCountLocal=${ORRA_LOCAL_RAYS:-16}" \
    "-ini:Engine:[SystemSettings]:r.Shadow.Virtual.SMRT.SamplesPerRayLocal=8" \
    "-ini:Engine:[SystemSettings]:r.Shadow.Virtual.SMRT.MaxRayAngleFromLight=0.05" \
    "-ini:Engine:[SystemSettings]:r.Shadow.Virtual.OnePassProjection=0" \
    "-ini:Engine:[SystemSettings]:r.SSS.Scale=${ORRA_SCATTER_SCALE:-1.45}" \
    "-ini:Engine:[SystemSettings]:r.SSS.Burley.NumSamplesOverride=64" \
    "-ini:Engine:[SystemSettings]:r.AntiAliasingMethod=${ORRA_AA:-2}" \
    "-ini:Engine:[SystemSettings]:r.TemporalAACurrentFrameWeight=${ORRA_HISTORY_WEIGHT:-0.04}" \
    "-ini:Engine:[SystemSettings]:r.TemporalAAFilterSize=0.72" \
    "-ini:Engine:[SystemSettings]:r.DOF.Gather.ResolutionDivisor=${ORRA_DOF_DIVISOR:-1}" \
    "-ini:Engine:[SystemSettings]:r.DOF.Gather.RingCount=5" \
    "-ini:Engine:[SystemSettings]:r.DOF.Recombine.Quality=2" \
    "-ini:Engine:[SystemSettings]:r.ScreenPercentage=${ORRA_SCALE:-110}" \
    "-ini:Engine:[SystemSettings]:r.Tonemapper.Sharpen=${ORRA_SHARPEN:-0.28}" "$@"

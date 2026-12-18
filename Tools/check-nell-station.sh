#!/bin/bash
# Numerical check of one playable station or the complete course.
set -euo pipefail
cd "$(dirname "$0")/.."
station=${1:-}
case "$station" in
    [3-9]) export ORRA_LOG=NellReviewStation$station
           set -- "-YardReviewStation=$station" ;;
    starts) export ORRA_LOG=NellJumpStartsCheck
            set -- -YardReviewStation=5 -YardJumpStarts ;;
    dash|--dash) export ORRA_LOG=NellDashJumpCheck
            set -- -YardReviewStation=9 -YardDashJump ;;
    run)   export ORRA_LOG=NellRunCourseCheck
           set -- -YardReviewStation=4 -YardRunCourse ;;
    all)   export ORRA_LOG=NellReviewCourse
           set -- ;;
    *) echo "Usage: $0 STATION (3 through 9, starts, dash, run or all)" >&2; exit 2 ;;
esac
# ORRA_TRACE=1 also records what each leg was asked to do (YARD_LEG).
./"Play Nell Yard.command" -YardFilm -YardCourse -YardReview "$@" ${ORRA_TRACE:+-YardLegTrace} \
    -nullrhi -NoSound -unattended -ExecCmds="t.MaxFPS 0"
log=AliceSlop/Saved/$ORRA_LOG.log
if [[ "$station" == all ]]; then
    python3 -B Tools/check-nell-course.py --review-log "$log"
elif [[ "$station" == starts ]]; then
    python3 -B Tools/check-nell-jump-starts.py "$log"
elif [[ "$station" == dash || "$station" == --dash ]]; then
    python3 -B Tools/check-nell-dash-jump.py "$log"
elif [[ "$station" == run ]]; then
    grep -Fq "YARD_REVIEW_STATION 4 480" "$log"
else
    grep -Fq "YARD_REVIEW_STATION $station 480" "$log"
fi
python3 -B Tools/check-nell-transitions.py "$log" --require-hands
# Station 3 holds a steady walk and the run route a steady jog and sprint.
# Arms must swing with the opposite leg in the final joint chains. Station 4
# only runs either side of a jump, so it has no steady span to require.
if [[ "$station" == 3 || "$station" == run || "$station" == all ]]; then
    python3 -B Tools/check-nell-gait.py "$log" --require-walk
elif [[ "$station" == 4 ]]; then
    python3 -B Tools/check-nell-gait.py "$log"
fi
if [[ "$station" == 9 || "$station" == all ]]; then
    python3 -B Tools/check-nell-trunk.py "$log"
    python3 -B Tools/check-nell-jump.py "$log"
fi

#!/usr/bin/env bash
# Sample a single running development referee. All capture files belong to its local match folder.
set -euo pipefail

pid=${1:?supply the dedicated server PID}
binary=${2:?supply the staged referee executable}
output=${3:?supply the match capture folder}
seconds=${4:-75}
perf_tool=${SKIRMBALL_PERF:-perf}
[[ $pid =~ ^[1-9][0-9]*$ && $seconds =~ ^[1-9][0-9]*$ && $seconds -le 300 ]]
[[ -d $output && $(realpath "/proc/$pid/exe") == "$(realpath "$binary")" ]]

thread=$pid
for task in /proc/"$pid"/task/*; do
    if IFS= read -r name < "$task/comm" && [[ $name == GameThread ]]; then
        thread=${task##*/}
        break
    fi
done
read_clock() {
    python3 -c 'import json, time; a=time.monotonic_ns(); wall=time.time_ns(); b=time.monotonic_ns(); print(json.dumps({"monotonic_ns":(a+b)//2,"utc_ns":wall,"uncertainty_ns":b-a}))'
}
folder=$(mktemp -d "$output/referee-cpu-XXXXXXXX")
read_clock > "$folder/clocks.jsonl"
printf '%s\n' "$thread" > "$folder/thread.txt"
# Keep perf's streaming file on the native filesystem, including for match folders on a Windows volume.
recording=$(mktemp "${TMPDIR:-/tmp}/skirmball-referee-XXXXXXXX.data")
trap 'rm -f -- "$recording"' EXIT
events=(-e 'cpu-clock/period=5000000/u')
if [[ ${SKIRMBALL_PERF_HARDWARE:-0} == 1 ]]; then
    events+=(-e 'instructions/period=12000000/u' -e 'cycles/period=16000000/u')
fi
if ! "$perf_tool" record --clockid mono "${events[@]}" --no-inherit -t "$thread" \
    --call-graph fp --no-buildid-cache -o "$recording" -- sleep "$seconds" 2> "$folder/record.log"; then
    cat "$folder/record.log" >&2
    exit 1
fi
cp -- "$recording" "$folder/referee.data"
read_clock >> "$folder/clocks.jsonl"
"$perf_tool" report -i "$folder/referee.data" --stdio --no-children --sort symbol,dso --percent-limit 1 > "$folder/summary.txt"
"$perf_tool" script --ns --no-inline --max-stack 1 -F tid,time,event,period,ip,sym,dso -i "$folder/referee.data" > "$folder/leaves.txt"
printf '%s\n' "$folder"

# usage: run.sh <base port> <log folder>    every live test once
cd "$(dirname "$0")"; SP="$(cygpath -u "$NMF_SP")"; base=$1; OUT="$SP/logs/$2"; mkdir -p "$OUT"
jobs_list=("v_view.py P" "v_links.py a P" "v_links.py b P" "v_links.py c P" "v_flash.py P mermaid" "v_flash.py P image" "v_mermaid.py kinds P" "v_mermaid.py error P" "v_mermaid.py scroll P" "v_mermaid.py print P" "v_mermaid.py theme P" "v_mermaid.py tabs P" "v_sync.py plain P" "v_sync.py real P" "v_sync.py spec P" "v_sync.py mixed P" "v_keys.py type P" "v_keys.py short P" "v_keys.py edit P" "v_edit.py short P" "v_edit.py tab P" "v_edit.py enter P" "v_edit.py paste P" "v_misc.py nowv P" "v_misc.py status P" "v_misc.py statsoff P" "v_misc.py ansi P" "v_misc.py exc P" "v_misc.py perf P" "v_set.py dialog P" "v_set.py export P" "v_set.py saveas P" "v_more.py big P" "v_more.py net P" "v_more.py outline P" "v_more.py undo P" "v_more.py print P" "v_more.py copy P" "v_more.py apply P" "v_crash.py P" "v_tool.py P" "n_test.py bars P new" "v_dbg.py P" "v_mem.py P" "v_first.py hidden P" "v_first.py real P")
i=0
for j in "${jobs_list[@]}"; do i=$((i+1)); p=$((base+i)); c="${j/ P/ $p}"; name=$(echo "$j" | sed 's/ P / /; s/ P$//; s/\.py//; s/ new$//; s/ /_/g')
  if [ -n "$NMF_ONLY" ] && ! echo "$name" | grep -qE "$NMF_ONLY"; then continue; fi
  (NMF_VARIANT=new timeout 240 python $c > "$OUT/$name.txt" 2>&1; r=$?; echo "[exit $r]" >> "$OUT/$name.txt"; echo "$(date +%T) $name exit $r") &
  while [ $(jobs -r | wc -l) -ge ${NMF_JOBS:-2} ]; do sleep .3; done
done; wait

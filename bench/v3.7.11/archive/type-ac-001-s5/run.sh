# $1 oltpc|keys  $2 out  rest: driver arguments
S=~/bench-runs/type-ac-001/s5; only=$1; out=$2; shift 2
D=tools/vheap_aa_001_close.py; [ $only = keys ] && D=tools/key_ab_001_close.py
date; python3 $D --a $S/server-A --b $S/server-B --oltpc $S/oltpc --workdir $S/work-$only --only $only --out $S/$out.json "$@" || echo FAILED; date
python3 $D --report $S/$out.json
echo RUN-END

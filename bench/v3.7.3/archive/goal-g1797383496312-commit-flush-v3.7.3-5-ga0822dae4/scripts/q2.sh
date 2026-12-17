for x in "v2-cow64m cow64m" "v2-never never" "v2-auto auto"; do set -- $x; ./locked.sh measure $1 ./cellv.sh $1 DBC01-KDS-v3.7.0-JA $PWD/kds_server-A $2 60 150 45; done

n=0; for x in JB JA JC JA JB JC; do n=$((n+1)); ./locked.sh measure v3-$n-$x ./cellv.sh v3-$n-$x DBC01-KDS-v3.7.0-$x $PWD/kds_server-A auto 60 150 20; done

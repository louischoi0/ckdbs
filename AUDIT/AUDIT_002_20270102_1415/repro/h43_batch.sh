#!/bin/bash
# batch.sh <tag> <port> <secs> : the config list read from stdin, one run a line: "<seed> <args...>"
tag=$1; port=$2; secs=$3
while read -r seed args; do [ -z "$seed" ] && continue; "$(dirname "$0")/h43_go.sh" $tag-$seed.txt $seed $secs _port=$port _name=$tag-$seed $args; done

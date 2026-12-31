#!/bin/bash
# Keep an independent gzip stream per payload. Verify the uncompressed signature before any retirement.
set -euo pipefail
test -n "$RC"
cmp available.sha256 files.sha256
test "$(wc -l <files.sha256)" -eq 8
dest=../../checkpoints/history
mkdir -p "$dest"
while read -r hash path;do
    [[ "$hash" =~ ^[0-9a-f]{64}$ && "$path" =~ ^goal_crm[23]/(adapted_mesh_adap_0000[12]\.su2|restart_flow_adap_0000[12]\.dat)$ ]]
    file=$dest/$path.gz
    test ! -L "$file"
    if test ! -e "$file";then
        test ! -e "$file.part"
        test "$(df --output=avail -B1 .|tail -1)" -gt 10000000000
        mkdir -p "$(dirname "$file")"
        ssh -n -o BatchMode=yes -o ServerAliveInterval=30 nodevg-a-1_ "cd $RC && nice -n19 cat $path" |gzip -n -1 >"$file.part"
        test "$(gzip -cd "$file.part" |sha256sum)" = "$hash  -"
        mv "$file.part" "$file"
    else
        test "$(gzip -cd "$file" |sha256sum)" = "$hash  -"
    fi
    echo "$hash  $path"
done <files.sha256

#!/bin/bash
# Downloads the SNAP graphs used in the paper into data/snap/ (not committed). OWNER: Navaira.
# Usage: bash data/gen/download_snap.sh [livejournal]
cd "$(dirname "$0")/../.." || exit 1
mkdir -p data/snap
get() {  # name
    if [ -f "data/snap/$1.txt" ]; then echo "have $1"; return; fi
    echo "downloading $1"
    curl -fL "https://snap.stanford.edu/data/$1.txt.gz" -o "data/snap/$1.txt.gz" || { echo "FAILED $1"; return 1; }
    gunzip -f "data/snap/$1.txt.gz"
}
get email-Enron
get web-Google
get web-BerkStan
[ "$1" = "livejournal" ] && get soc-LiveJournal1
ls -lh data/snap/

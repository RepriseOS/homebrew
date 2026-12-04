#!/bin/sh
set -eu
. ./tools/fetch.sh
krakatau=b2362f6296e1fdf7d0e04ca957f5a26bc45490e2
fetch krakatau.tar.gz "https://codeload.github.com/Storyyeller/Krakatau/tar.gz/$krakatau" \
    dd295b1c3a30c2eb0232a0d0c67d901b7a3dc454d08b1dc48a8cb13410036dc0

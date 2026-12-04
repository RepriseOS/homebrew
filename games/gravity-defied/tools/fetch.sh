#!/bin/sh
set -eu
mkdir -p vendor

. ../j2me/tools/fetch.sh

fetch gdtr.jar https://gdtr.net/dl/original \
    9fdd12383fbcbc87a0df5d7c9533b5b31716580115d9e4937889f60a7edcbf8f

fetch() {
    file=vendor/$1
    url=$2
    checksum=$3
    if [ -f "$file" ] && printf '%s  %s\n' "$checksum" "$file" | shasum -a 256 -c - --status; then
        return
    fi

    part=$(mktemp "$file.XXXXXX")
    trap 'rm -f "$part"' EXIT
    curl -fL "$url" -o "$part"
    printf '%s  %s\n' "$checksum" "$part" | shasum -a 256 -c -
    mv "$part" "$file"
    trap - EXIT
}


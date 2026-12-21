#!/usr/bin/env bash
# Run from the desired CSL directory with Bash 3.2+, curl and unzip.
set -o pipefail
listing='https://drive.google.com/drive/folders/0B8hGoqCV5Z5AcTM4ZWhIX2RZT2M?resourcekey=0-axkxF99alUJ8uKL_24aItQ'
support='https://forums.x-plane.org/forums/forum/457-livetraffic-support/'
stage='Preparing installation'
target="$PWD/Bluebell"

fail() {
    printf 'Installation failed - %s - %s\nSupport: %s\n' "$stage" "$1" "$support" >&2
    exit 1
}

download() {
    curl -fL --progress-bar --retry 2 --connect-timeout 30 -o "$temp" "$1" ||
        fail "Download failed (curl exit code $?). See the message above."
}

printf 'Install Bluebell CSL models into %s and replace matching files? [y/N]: ' "$target"
IFS= read -r answer
case "$answer" in
    [yY]|[yY][eE][sS]) ;;
    *) echo 'Installation cancelled.'; exit 0 ;;
esac

for tool in curl unzip; do
    command -v "$tool" >/dev/null || fail "Required command missing: $tool."
done
mkdir -p "$target" && cd "$target" || fail "Cannot open $target."
temp=$(mktemp ./bluebell.XXXXXXXX) || fail 'Cannot create temporary download.'
trap 'rm -f "$temp"' EXIT
trap 'fail "Installation interrupted."' HUP INT TERM

stage='Reading Google Drive folder'
echo "$stage..."
download "$listing"
# Split HTML into tags before matching Drive's file ID and filename tooltips.
export LC_ALL=C
files=$(tr '>' '\n' < "$temp" |
    sed -nE 's/.*data-id="([A-Za-z0-9_-]+)"[^>]*data-tooltip="([A-Za-z0-9_ .-]+\.zip)[ "].*/\1 \2/p' |
    awk '!seen[$1]++') || fail 'Cannot read the Google Drive listing.'
for part in Airbus{1,2} Boeing{1,2,3} GA Heli Jets Mil Props Repaints Virtual; do
    grep -Eq "^[A-Za-z0-9_-]+ BB_$part[.]zip$" <<< "$files" ||
        fail "Missing BB_$part.zip in the Google Drive listing."
done

total=$(awk 'END {print NR}' <<< "$files")
index=0
while read -r id name; do
    ((index++))
    stage="[$index/$total] Downloading $name"
    echo "$stage..."
    download "https://drive.usercontent.google.com/download?id=$id&export=download&confirm=t"
    [[ $(head -c 2 "$temp") == PK ]] ||
        fail 'Google Drive did not return a ZIP file. Check download permissions or quota.'

    # Merge directory trees, replacing only matching files.
    stage="[$index/$total] Extracting $name"
    echo "$stage..."
    unzip -oq "$temp" </dev/null || fail 'Extraction failed. Check the archive, disk space and permissions.'
done <<< "$files"

stage='Verifying model folders'
shopt -s dotglob nullglob
folders=(*/)
(( ${#folders[@]} )) || fail 'No model folders found.'
for folder in "${folders[@]}"; do
    [[ -f "$folder/xsb_aircraft.txt" ]] || fail "Missing xsb_aircraft.txt in ${folder%/}."
done
stage='Removing temporary download'
rm -f "$temp" || fail "Cannot remove $temp."
trap - EXIT
echo "Installed $index Bluebell ZIPs into $target (${#folders[@]} model folders verified)."

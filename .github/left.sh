#!/bin/sh
# Only in this fork, for try.yml: `left.sh take NAME` gets what the last run of any branch left of what Blood and the linker have made, `left.sh leave NAME` packs that for the next.
cd "$HOME" || exit 0
case $1 in
    take)
        id=$(gh api "repos/$GITHUB_REPOSITORY/actions/artifacts?name=left-$2&per_page=1" --jq '.artifacts[0].id // empty')
        [ -n "$id" ] || { echo 'There is nothing yet'; exit 0; }
        curl -fsSL -H "Authorization: Bearer $GH_TOKEN" -o left.zip "https://api.github.com/repos/$GITHUB_REPOSITORY/actions/artifacts/$id/zip" && unzip -q left.zip && tar -I zstd -xf left.tar.zst || echo 'It could not be read'
        rm -f left.zip left.tar.zst ;;
    leave) tar -I 'zstd -3 -T0' -cf "$GITHUB_WORKSPACE/left.tar.zst" --ignore-failed-read $(ls -d .cache/blood pack/made 2> /dev/null) ;;
esac
du -sh .cache/blood/* .cache/blood/*/* pack/made 2> /dev/null | sort -rh | head -12
ls -la "$GITHUB_WORKSPACE/left.tar.zst" 2> /dev/null || true

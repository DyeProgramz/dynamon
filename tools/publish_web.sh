#!/usr/bin/env bash
# Builds the web version with Emscripten and commits it to the gh-pages branch.
# Usage: tools/publish_web.sh [--push]
#   EMSDK  path to emsdk (default ~/emsdk)
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build="$root/build-web"
pages="$root/build-pages"
emsdk="${EMSDK:-$HOME/emsdk}"

cd "$root"
git submodule update --init --recursive

# evogen generates the engine's code; build it once inside the submodule
if [[ ! -x evogine/tools/evogen/bin/evogen ]]; then
    make -C evogine configure-evogen PLATFORM=linux TOOLCHAIN=clang CONFIGURATION=Release
    make -C evogine build-evogen PLATFORM=linux CONFIGURATION=Release
fi

# shellcheck disable=SC1091
source "$emsdk/emsdk_env.sh" > /dev/null
cmake -S . -B "$build" \
    --toolchain="$root/evogine/src/platform/emscripten/toolchain/emscripten.cmake" \
    -DCMAKE_BUILD_TYPE=Release
cmake --build "$build" -j"$(nproc)"

# gh-pages lives in its own worktree so the main checkout is untouched
if [[ ! -d "$pages" ]]; then
    if git show-ref --verify --quiet refs/heads/gh-pages; then
        git worktree add "$pages" gh-pages
    elif git ls-remote --exit-code --heads origin gh-pages > /dev/null 2>&1; then
        git fetch origin gh-pages:gh-pages
        git worktree add "$pages" gh-pages
    else
        git worktree add --detach "$pages"
        git -C "$pages" checkout --orphan gh-pages
        git -C "$pages" rm -rfq .
    fi
fi

find "$pages" -mindepth 1 -maxdepth 1 ! -name .git -exec rm -rf {} +
cp "$build/dynamon.html" "$pages/index.html"
cp "$build/dynamon.js" "$build/dynamon.wasm" "$build/dynamon.data" "$pages/"
touch "$pages/.nojekyll"
cat > "$pages/README.md" << EOF
# Dynamon web build

Built from \`$(git rev-parse --short HEAD)\` of the main branch with \`tools/publish_web.sh\`.
Open \`index.html\` through a web server (GitHub Pages serves this branch).
EOF

git -C "$pages" add -A
if git -C "$pages" diff --cached --quiet; then
    echo "gh-pages is already up to date"
else
    git -C "$pages" commit -q -m "Web build of $(git rev-parse --short HEAD)"
    echo "Committed web build to gh-pages"
fi

if [[ "${1:-}" == "--push" ]]; then
    git -C "$pages" push -u origin gh-pages
fi

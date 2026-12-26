#!/bin/sh
# Puts the newest release of Hemoglobin into ~/.local, or wherever PREFIX says. The same line again updates it.
#
#     curl -fsSL https://raw.githubusercontent.com/G-man3207/Hemoglobin/main/install.sh | sh
set -eu

stop() {
    echo "Hemoglobin: $1" >&2
    exit 1
}

# In a function, so that nothing runs of a script that arrived in part.
main() {
    to=${PREFIX:-$HOME/.local}
    cpu=$(uname -m)
    case "$(uname -s) $cpu" in
        'Linux x86_64') grep -qw avx2 /proc/cpuinfo || stop 'It needs a processor with AVX2, as those since 2015 have it.' ;;
        'Linux aarch64') ;;
        *) stop 'So far there are only builds for Linux, on x86-64 and arm64.' ;;
    esac
    new=$(mktemp -d)
    trap 'rm -rf "$new"' EXIT
    curl -fL --progress-bar "https://github.com/G-man3207/Hemoglobin/releases/latest/download/hemoglobin-linux-$cpu.tar.gz" | tar -xz -C "$new" || stop 'The download failed.'
    version=$("$new/bin/hemo" --version) || stop 'It does not run here. It needs glibc 2.34 or later.'
    mkdir -p "$to/bin"
    # A browser that is running keeps the file that it was started from.
    mv -f "$new/bin/hemo" "$to/bin/"
    cp -R "$new/share" "$to/"
    ! command -v update-desktop-database > /dev/null || update-desktop-database -q "$to/share/applications" || true
    echo "$version is in $to/bin."
    case ":$PATH:" in
        *":$to/bin:"*) ;;
        *) echo "That folder isn't in your PATH yet: export PATH=\"$to/bin:\$PATH\"" ;;
    esac
    echo 'Run "hemo" for the window, or "hemo help" for what agents and scripts can do.'
}

main

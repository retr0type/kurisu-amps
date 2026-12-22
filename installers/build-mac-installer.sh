#!/bin/bash
# Kurisu 1.4.1 — macOS installer builder (pkgbuild + productbuild).
#
# Run on Chris's Mac AFTER the plugin has been built (the artefacts
# are located under whichever CMake build dir produced them — see
# the Fix 38 resolution below). Produces
# dist/Kurisu-1.4.1.MacOS.Installer.pkg which installs:
#   Kurisu.vst3        -> /Library/Audio/Plug-Ins/VST3
#   Kurisu.component   -> /Library/Audio/Plug-Ins/Components
#   Kurisu.app         -> /Applications
#   Kurisu-User-Manual-EN.pdf, Kurisu-User-Manual-JP.pdf
#                      -> /Library/Application Support/Kurisu/Manuals
#
# The Manuals location is one of the two places the About page's
# "User Manual (PDF)" button looks for a local copy (the other is
# ~/Library/Chris Hale/Kurisu/Manuals). The PDFs themselves are a
# release-stage deliverable: drop them in manuals/ next to this
# script's project root before running. If they are missing, the
# installer is still built WITHOUT the docs component and the button
# falls back to the online copies on the GitHub release.
#
# The installer is UNSIGNED (no Developer ID): Gatekeeper will warn;
# right-click -> Open bypasses it, as the manuals describe.
#
# Fix 31: the script SELF-VERIFIES before declaring success — the
# generated distribution.xml is asserted free of literal "\n" sequences,
# and the finished .pkg is expanded with pkgutil and checked for every
# expected component package. (A build once shipped a .pkg whose
# manuals component silently never installed; the build must now fail
# loudly instead of the user discovering it after installing.)
#
# Post-1.3.5 tooling (2026-12-21): the script ends by printing the
# finished installer's SHA-256 in release-notes form, saving it to a
# sidecar file next to the .pkg, and copying it to the clipboard when
# pbcopy is available — the release hash is part of the build output
# now, not a separate manual command afterwards.
#
# Standardised output name (2026-12-21, §A46): the .pkg is built
# directly under its release name, Kurisu-$VERSION.MacOS.Installer.pkg
# — the name the GitHub release ships — so there is no rename step
# between building and uploading, and the hash line below names the
# real file on disk.

set -euo pipefail
cd "$(dirname "$0")/.."
PROJECT_ROOT="$(pwd)"
# §A53: build-mac.command invokes the LOCAL MIRROR's copy of this
# script (~/KurisuBuild/source/installers/), so in that flow
# PROJECT_ROOT, the manuals below and DIST all resolve inside
# the mirror — nothing the installer build reads lives on
# DriveFS. The wrapper then copies the finished .pkg (only)
# back into the real project's dist/ and re-hashes the delivered
# copy for the release block. Run standalone from a project
# folder, this script behaves exactly as before: PROJECT_ROOT
# is that folder and the .pkg lands in its dist/.
VERSION="1.4.1"
# Fix 38: locate the artefacts instead of hardcoding build-make —
# the pre-flight used to fail before pkgbuild even ran whenever
# the plugin had been built into a differently-named CMake build
# directory.
#
# §A52: the build tree now lives OUTSIDE the project folder, at
# ~/KurisuBuild/build-make on the build machine (building inside
# the synced Drive folder broke CMake's timestamp logic — see
# build-mac.command). Resolution order: $BUILD_DIR when set (an
# absolute path is used as-is — that is what build-mac.command
# passes; a relative value is still read as relative to the
# project root, as before), else the local default
# ~/KurisuBuild/build-make, else the first Kurisu_artefacts/
# Release found under ~/KurisuBuild or the project root. If none
# exists, the MISSING ARTEFACT check below fails loudly, as
# before.
if [ -n "${BUILD_DIR:-}" ]; then
    case "$BUILD_DIR" in
        /*) ARTEFACTS="$BUILD_DIR/Kurisu_artefacts/Release" ;;
        *)  ARTEFACTS="$PROJECT_ROOT/$BUILD_DIR/Kurisu_artefacts/Release" ;;
    esac
else
    ARTEFACTS="$HOME/KurisuBuild/build-make/Kurisu_artefacts/Release"
fi
if [ ! -d "$ARTEFACTS" ]; then
    FOUND="$(find "$HOME/KurisuBuild" "$PROJECT_ROOT" -maxdepth 5 -type d -path "*Kurisu_artefacts/Release" 2>/dev/null | head -n 1 || true)"
    if [ -n "$FOUND" ]; then
        ARTEFACTS="$FOUND"
        echo "Artefacts not in the expected build folder — using found directory: $ARTEFACTS"
    fi
fi
DIST="$PROJECT_ROOT/dist"
WORK="$DIST/pkg-work"

VST3="$ARTEFACTS/VST3/Kurisu.vst3"
AU="$ARTEFACTS/AU/Kurisu.component"
APP="$ARTEFACTS/Standalone/Kurisu.app"

for p in "$VST3" "$AU" "$APP"; do
    if [ ! -d "$p" ]; then
        echo "MISSING ARTEFACT: $p" >&2
        echo "Build the plugin first (cmake --build <build dir>), or set BUILD_DIR to the build directory you used." >&2
        exit 1
    fi
done

rm -rf "$WORK"
mkdir -p "$WORK/plugins-root/Library/Audio/Plug-Ins/VST3" \
         "$WORK/plugins-root/Library/Audio/Plug-Ins/Components" \
         "$WORK/plugins-root/Applications"
cp -R "$VST3" "$WORK/plugins-root/Library/Audio/Plug-Ins/VST3/"
cp -R "$AU"   "$WORK/plugins-root/Library/Audio/Plug-Ins/Components/"
cp -R "$APP"  "$WORK/plugins-root/Applications/"
# pkgbuild writes into staged bundles while inferring components;
# copied artefacts can carry read-only files, which otherwise
# spams "write: Permission denied" during the build.
chmod -R u+w "$WORK/plugins-root"

pkgbuild --root "$WORK/plugins-root" \
         --identifier com.chrishale.kurisu.plugins \
         --version "$VERSION" \
         "$WORK/plugins.pkg"

COMPONENTS="    <pkg-ref id=\"com.chrishale.kurisu.plugins\"/>"
PKGREFS="    <pkg-ref id=\"com.chrishale.kurisu.plugins\">plugins.pkg</pkg-ref>"

MANUALS_STAGED=0
MANUAL_EN="$PROJECT_ROOT/manuals/Kurisu-User-Manual-EN.pdf"
MANUAL_JP="$PROJECT_ROOT/manuals/Kurisu-User-Manual-JP.pdf"
if [ -f "$MANUAL_EN" ] && [ -f "$MANUAL_JP" ]; then
    mkdir -p "$WORK/manuals-root/Library/Application Support/Kurisu/Manuals"
    cp "$MANUAL_EN" "$MANUAL_JP" "$WORK/manuals-root/Library/Application Support/Kurisu/Manuals/"
    # §A54: normalise permissions on the STAGED copies. Files that
    # arrive via Google Drive can carry mode 600 (-rw-------); the
    # old zip route delivered 644, which is why this never bit
    # before the Drive move. Without this, pkgbuild faithfully
    # packages 600 and the installer lays the manuals down as
    # root:600 in /Library/Application Support/Kurisu/Manuals —
    # unreadable by the user's own account, so the About page's
    # manual button fails with "could not be opened". a+rX adds
    # read for everyone and execute only where it already exists
    # or on directories (PDFs land 644, directories 755); u+w is
    # kept from the previous line so the staged tree stays
    # owner-writable for pkgbuild. Only the staged copies under
    # $WORK are touched — the project/mirror originals keep
    # whatever modes they arrived with.
    chmod -R u+w,a+rX "$WORK/manuals-root"
    pkgbuild --root "$WORK/manuals-root" \
             --identifier com.chrishale.kurisu.manuals \
             --version "$VERSION" \
             "$WORK/manuals.pkg"
    # Fix 31: append via printf so the newline is a real newline by
    # construction — a "\n" inside a plain double-quoted bash string
    # stays two literal characters and would corrupt the XML below.
    printf -v COMPONENTS_ADD '\n    <pkg-ref id="com.chrishale.kurisu.manuals"/>'
    COMPONENTS="$COMPONENTS$COMPONENTS_ADD"
    printf -v PKGREFS_ADD '\n    <pkg-ref id="com.chrishale.kurisu.manuals">manuals.pkg</pkg-ref>'
    PKGREFS="$PKGREFS$PKGREFS_ADD"
    MANUALS_STAGED=1
    echo "Manuals component included (EN + JP PDFs)."
else
    echo "NOTE: manuals/Kurisu-User-Manual-EN.pdf and/or -JP.pdf not found —"
    echo "      building the installer WITHOUT the manuals component."
    echo "      The About page's manual button will use the online copies."
fi

cat > "$WORK/distribution.xml" <<EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="1">
    <title>Kurisu $VERSION</title>
    <options customize="never" require-scripts="false"/>
    <choices-outline>
        <line choice="default"/>
    </choices-outline>
    <choice id="default" title="Kurisu">
$COMPONENTS
    </choice>
$PKGREFS
</installer-gui-script>
EOF

# Fix 31 self-check 1 of 2: the generated XML must contain no literal
# backslash-n sequences (the signature of a quoting bug in the appends
# above) and must name the manuals package whenever manuals were staged.
if grep -qF '\n' "$WORK/distribution.xml"; then
    echo "ERROR: distribution.xml contains literal \\n sequences —" >&2
    echo "the XML generation above is broken. Installer NOT built." >&2
    exit 1
fi
if [ "$MANUALS_STAGED" = "1" ] && ! grep -qF '>manuals.pkg<' "$WORK/distribution.xml"; then
    echo "ERROR: manuals were staged but distribution.xml does not" >&2
    echo "reference manuals.pkg. Installer NOT built." >&2
    exit 1
fi

mkdir -p "$DIST"
# §A46: the standardised release name, built directly — no rename.
PKG_FILE="$DIST/Kurisu-$VERSION.MacOS.Installer.pkg"
productbuild --distribution "$WORK/distribution.xml" \
             --package-path "$WORK" \
             "$PKG_FILE"

# Fix 31 self-check 2 of 2: expand the finished product and confirm
# every expected component package is actually inside it.
EXPAND_DIR="$WORK/expanded"
rm -rf "$EXPAND_DIR"
# NOTE: no mkdir here — pkgutil --expand creates the destination itself
# and fails with "Error 17: File exists" if it already exists. (First
# real run of this script, 2026-12-20, tripped exactly that; the stub
# pkgutil used in the VM test did not model the rule.)
pkgutil --expand "$PKG_FILE" "$EXPAND_DIR"

EXPECTED="plugins.pkg"
if [ "$MANUALS_STAGED" = "1" ]; then
    EXPECTED="$EXPECTED manuals.pkg"
fi
FOUND=""
for comp in $EXPECTED; do
    if [ -e "$EXPAND_DIR/$comp" ]; then
        FOUND="$FOUND $comp"
    else
        echo "ERROR: built installer is MISSING component $comp —" >&2
        echo "the .pkg at $PKG_FILE is incomplete and" >&2
        echo "must not be shipped. Contents found:" >&2
        ls "$EXPAND_DIR" >&2
        exit 1
    fi
done

echo "Built $PKG_FILE"
echo "Installer verified: components present:$FOUND"

# --- SHA-256 -------------------------------------------------------
# The release flow needs this installer's SHA-256 for the GitHub
# release notes. Since §A46 the file on disk IS the release file
# (Kurisu-$VERSION.MacOS.Installer.pkg), so the hash line simply
# names it. The same line is written to a sidecar
# (<installer>.sha256) and, when pbcopy exists, copied to the
# clipboard — neither the sidecar nor the clipboard may fail the
# build, so both are guarded.
SHA256="$(shasum -a 256 "$PKG_FILE" | awk '{print $1}')"
HASH_LINE="$SHA256  $(basename "$PKG_FILE")"
printf '%s\n' "$HASH_LINE" > "$PKG_FILE.sha256"
if command -v pbcopy >/dev/null 2>&1; then
    printf '%s' "$HASH_LINE" | pbcopy || true
fi
echo ""
echo "===== SHA-256 ====="
echo "$HASH_LINE"
echo "==================="
echo "Saved to $PKG_FILE.sha256 (and copied to the clipboard when pbcopy is available)."

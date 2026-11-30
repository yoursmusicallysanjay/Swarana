#!/bin/bash
# Builds Swarana-<version>-macOS.pkg (AU + VST3 + Standalone) from a finished Release build.
# Optional signing:  APP_SIGN_ID="Developer ID Application: Name (TEAMID)"  INSTALLER_SIGN_ID="Developer ID Installer: Name (TEAMID)"
# Optional notarisation: NOTARY_PROFILE=<keychain profile created with 'xcrun notarytool store-credentials'>
set -e
cd "$(dirname "$0")/.."
VER=$(cat VERSION)
ART=build/Tanpura_artefacts/Release
OUT=dist; STAGE=$(mktemp -d); mkdir -p "$OUT"
if [ -n "$APP_SIGN_ID" ]; then
  for b in "$ART/AU/Swarana.component" "$ART/VST3/Swarana.vst3" "$ART/Standalone/Swarana.app"; do
    codesign --force --deep --options runtime --timestamp --sign "$APP_SIGN_ID" "$b"; done
fi
mkdir -p "$STAGE/au/Library/Audio/Plug-Ins/Components" "$STAGE/vst3/Library/Audio/Plug-Ins/VST3" "$STAGE/app/Applications"
cp -R "$ART/AU/Swarana.component" "$STAGE/au/Library/Audio/Plug-Ins/Components/"
cp -R "$ART/VST3/Swarana.vst3"    "$STAGE/vst3/Library/Audio/Plug-Ins/VST3/"
cp -R "$ART/Standalone/Swarana.app" "$STAGE/app/Applications/"
pkgbuild --root "$STAGE/au"   --identifier com.sanjayramakrishnan.swarana.au   --version "$VER" "$STAGE/au.pkg"
pkgbuild --root "$STAGE/vst3" --identifier com.sanjayramakrishnan.swarana.vst3 --version "$VER" "$STAGE/vst3.pkg"
pkgbuild --root "$STAGE/app"  --identifier com.sanjayramakrishnan.swarana.app  --version "$VER" "$STAGE/app.pkg"
cat > "$STAGE/dist.xml" <<X
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="1">
  <title>Swarana $VER</title>
  <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <choices-outline><line choice="au"/><line choice="vst3"/><line choice="app"/></choices-outline>
  <choice id="au"   title="Audio Unit (Logic, GarageBand)" description="Installs to /Library/Audio/Plug-Ins/Components"><pkg-ref id="com.sanjayramakrishnan.swarana.au"/></choice>
  <choice id="vst3" title="VST3 plugin" description="Installs to /Library/Audio/Plug-Ins/VST3"><pkg-ref id="com.sanjayramakrishnan.swarana.vst3"/></choice>
  <choice id="app"  title="Standalone app" description="Installs to /Applications"><pkg-ref id="com.sanjayramakrishnan.swarana.app"/></choice>
  <pkg-ref id="com.sanjayramakrishnan.swarana.au">au.pkg</pkg-ref>
  <pkg-ref id="com.sanjayramakrishnan.swarana.vst3">vst3.pkg</pkg-ref>
  <pkg-ref id="com.sanjayramakrishnan.swarana.app">app.pkg</pkg-ref>
</installer-gui-script>
X
SIGN=(); [ -n "$INSTALLER_SIGN_ID" ] && SIGN=(--sign "$INSTALLER_SIGN_ID")
productbuild --distribution "$STAGE/dist.xml" --package-path "$STAGE" "${SIGN[@]}" "$OUT/Swarana-$VER-macOS.pkg"
if [ -n "$NOTARY_PROFILE" ]; then
  xcrun notarytool submit "$OUT/Swarana-$VER-macOS.pkg" --keychain-profile "$NOTARY_PROFILE" --wait
  xcrun stapler staple "$OUT/Swarana-$VER-macOS.pkg"
fi
echo "Built $OUT/Swarana-$VER-macOS.pkg"

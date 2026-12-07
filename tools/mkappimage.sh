#!/bin/sh
# C64 DigiGoat: build the Linux AppImage from build/appimage/digigoat
#
#   tools/mkappimage.sh OUTPUT.AppImage
#
# Needs appimagetool (APPIMAGETOOL, default: appimagetool in PATH) and Python
# with Pillow for the icon. The program embeds its resources; the examples,
# samples and docs are copied next to it (usr/bin) and to usr/share/doc.
set -e
cd "$(dirname "$0")/.."
OUT=${1:-C64DigiGoat-x86_64.AppImage}
APPIMAGETOOL=${APPIMAGETOOL:-appimagetool}
A=$(mktemp -d)/AppDir
mkdir -p $A/usr/bin $A/usr/share/applications $A/usr/share/icons/hicolor/256x256/apps $A/usr/share/doc/digigoat
strip -o $A/usr/bin/digigoat build/appimage/digigoat
cp -r examples samples $A/usr/bin/
[ -d lib/instruments ] && cp -r lib/instruments $A/usr/bin/
cp -r README.md LICENSE docs $A/usr/share/doc/digigoat/
python3 -c "
from PIL import Image
Image.open('res/logo1024.png').resize((256, 256), Image.LANCZOS).save('$A/digigoat.png')"
cp $A/digigoat.png $A/usr/share/icons/hicolor/256x256/apps/digigoat.png
ln -s digigoat.png $A/.DirIcon
cat > $A/digigoat.desktop <<'DESKTOP'
[Desktop Entry]
Type=Application
Name=C64 DigiGoat
GenericName=C64 Music Editor
Comment=C64 music editor: 3 SID voices and a digi sample track
Exec=digigoat %f
Icon=digigoat
Terminal=false
Categories=AudioVideo;Audio;
Keywords=C64;SID;tracker;chiptune;samples;music;
DESKTOP
cp $A/digigoat.desktop $A/usr/share/applications/
cat > $A/AppRun <<'APPRUN'
#!/bin/sh
# C64 DigiGoat AppImage start script
HERE="$(dirname "$(readlink -f "$0")")"
exec "$HERE/usr/bin/digigoat" "$@"
APPRUN
chmod +x $A/AppRun $A/usr/bin/digigoat
ARCH=x86_64 "$APPIMAGETOOL" --appimage-extract-and-run --no-appstream $A "$OUT"
chmod +x "$OUT"
rm -rf "$(dirname $A)"
echo "Written $OUT"

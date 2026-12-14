#!/bin/bash
# MH3U for PC: the program's folder, beside a build of MH3U.exe and zigcc.exe, as a player unpacks it, and with PACK=1 the
# release's zip and its SHA-256. Run by scripts/build_pc.sh after the build (Git Bash on Windows), with:
#   B      the build folder (its bin/ has MH3U.exe and zigcc.exe; the folder goes to B/MH3U, the zip to B)
#   ROOT   this app tree; MH4N its runtime (mh3n); TC llvm-mingw's root; SDL3 SDL 3.4.18 for Windows, installed
#   PY     Python 3.10 or newer; ID the PC code library id (mh3n tools/build_game.py --print-id --pc); PACK=1 the zip
# Nothing of the game goes in: each player builds the game's code library from their own copy.
set -e
: "${B:?}" "${ROOT:?}" "${MH4N:?}" "${TC:?}" "${SDL3:?}" "${PY:?}" "${ID:?}"
m() { cygpath -m "$1"; }
APP=MH3U
LIBRARIES="mh3u_code_native.dll and mh3g_jpn_code_native.dll"
README=README.txt
# the program's folder: what a player unpacks (the zip itself is made at the end)
D="$B/$APP"
mkdir -p "$D"
cp "$B/bin/$APP.exe" "$D/"
cp "$SDL3/bin/SDL3.dll" "$D/"
mkdir -p "$D/fonts"
cp "$ROOT/android/app/src/main/assets/fonts/JetBrainsMapleMono-SC.ttf" "$D/fonts/"
# (the app's own cheats, faster eating and drinking, MH3U's: the Android app's asset, read beside MH3U.exe)
mkdir -p "$D/cheats" && cp "$ROOT/android/app/src/main/assets/cheats/comer_rapido.txt" "$D/cheats/"
printf '%s\n' "$ID" > "$D/code_library_id.txt"
# the builder's: zigcc.exe and its tools (app_native/pc/pc_builder.cpp unpacks them: mh4n's tools/ and config/),
# checked to make the id
cp "$B/bin/zigcc.exe" "$D/"
"$PY" "$ROOT/scripts/pack_builder_tools.py" --pc "$(m "$MH4N")" "$(m "$D")/builder_tools.zip" "$ID" || exit 1
# the licenses (F1, Credits & Licenses, Licenses opens this folder): the Android app's, but its phone builder's and
# its phone GPU drivers' (libadrenotools), with what is the PC's own: the legal notice and the third-party notices with a
# paragraph on this version first, the PC builder's tools (app_native/pc/licenses/Builder-tools-PC.txt), llvm-mingw's
# runtime linked into MH4U.exe and zigcc.exe (its own license files), and Windows.txt: what each file of the folder is
A="$ROOT/android/app/src/main/assets/licenses"
L="$D/licenses"
rm -rf "$L" && mkdir -p "$L"
for f in "$A"/*.txt; do
  case "$(basename "$f")" in Builder-tools.txt|libadrenotools.txt|MH3U-LEGAL.txt|THIRD_PARTY_NOTICES.txt) ;; *) cp "$f" "$L/" ;; esac
done
{ echo "This notice also covers $APP for PC ($APP.exe), the same project's version for Windows. On PC, the region-specific code libraries are $LIBRARIES."
  echo; echo "Este aviso también cubre $APP para PC ($APP.exe), la versión para Windows del mismo proyecto. En PC, las librerías de código por región son $LIBRARIES."
  echo; tr -d '\r' < "$A/MH3U-LEGAL.txt"; } > "$L/MH3U-LEGAL.txt"
{ echo "These notices also cover $APP for PC ($APP.exe), the same project built for Windows: the parts below are in $APP.exe, or in SDL3.dll beside it, except what only the Android app has (its Java code and libraries, libadrenotools and the phone builder's launchers). $APP.exe also contains llvm-mingw's runtime (LLVM.txt, MinGW-w64.txt); Discord Rich Presence talks to the Discord app with the program's own code, no Discord library. The PC builder's downloads are in Builder-tools.txt."
  echo; tr -d '\r' < "$A/THIRD_PARTY_NOTICES.txt"; } > "$L/THIRD_PARTY_NOTICES.txt"
cp "$ROOT/app_native/pc/licenses/Builder-tools-PC.txt" "$L/Builder-tools.txt"
MW="$TC/x86_64-w64-mingw32/share/mingw32"
[ -f "$TC/LICENSE.TXT" ] && [ -f "$MW/COPYING.MinGW-w64-runtime.txt" ] || { echo "licenses: llvm-mingw's license files are not in $TC"; exit 1; }
{ echo "$APP.exe and zigcc.exe contain llvm-mingw's libc++, libc++abi, libunwind and compiler-rt, and SDL3.dll compiler-rt's builtins, linked statically, under the Apache License 2.0 with LLVM Exceptions (below)."
  echo; tr -d '\r' < "$TC/LICENSE.TXT"; } > "$L/LLVM.txt"
{ echo "$APP.exe, zigcc.exe and SDL3.dll contain the mingw-w64 runtime, and winpthreads where a part uses it, linked statically, under their licenses (below)."
  echo; tr -d '\r' < "$MW/COPYING.MinGW-w64-runtime.txt"; echo; tr -d '\r' < "$MW/COPYING.winpthreads.txt"; } > "$L/MinGW-w64.txt"
# (what the folder holds and where each license is, in English and Spanish)
{ echo "$APP for PC: what is in this folder, and where each license is."
  echo; echo "$APP.exe: the program, under the project's license (MH3U-GPL-3.0.txt) with its additional terms (MH3U-ADDITIONAL-TERMS.txt). THIRD_PARTY_NOTICES.txt lists the third-party code in it, each with its license file here (SDL3.txt, DearImGui.txt, glslang.txt, plume.txt, volk.txt, VulkanMemoryAllocator.txt, Vulkan-Headers.txt, fmt.txt, xxHash.txt, CityHash.txt, inih.txt, LodePNG.txt, bc7enc.txt, FSR1.txt, BasisUniversal.txt, Zstandard.txt, ENet.txt, libsecp256k1.txt, HIDAPI.txt, Fonts.txt, JetBrainsMapleMono-OFL.txt, SystemArchives.txt, MHGURecomp-MIT.txt, MHGU-Relink-MIT.txt), and llvm-mingw's runtime (LLVM.txt, MinGW-w64.txt)."
  echo; echo "SDL3.dll: SDL 3.4.18 (SDL3.txt)."
  echo; echo "fonts/JetBrainsMapleMono-SC.ttf: optional Simplified Chinese settings font (JetBrainsMapleMono-OFL.txt)."
  echo; echo "zigcc.exe, builder_tools.zip and code_library_id.txt: the project's own files, under its license (builder_tools.zip: the tools that make the game code). cheats: the project's own optional cheats, off."
  echo; echo "Nothing of the game is included: each player makes the region-specific game code libraries, $LIBRARIES, from their own copy of the game. To make it, the program downloads Python and Zig the first time (Builder-tools.txt). The Vulkan loader and the OpenGL driver are the graphics card's."
  echo; echo "Monster Hunter is a trademark of the Great C. This project is not affiliated with, endorsed by or sponsored by the Great C or the Great N (MH3U-LEGAL.txt)."
  echo; echo "----------------------------------------"
  echo; echo "$APP para PC: qué hay en esta carpeta y dónde está cada licencia."
  echo; echo "$APP.exe: el programa, con la licencia del proyecto (MH3U-GPL-3.0.txt) y sus términos adicionales (MH3U-ADDITIONAL-TERMS.txt). THIRD_PARTY_NOTICES.txt lista el código de terceros que lleva dentro, cada uno con su archivo de licencia aquí, y el runtime de llvm-mingw (LLVM.txt, MinGW-w64.txt)."
  echo; echo "SDL3.dll: SDL 3.4.18 (SDL3.txt)."
  echo; echo "fonts/JetBrainsMapleMono-SC.ttf: fuente opcional de ajustes en chino simplificado (JetBrainsMapleMono-OFL.txt)."
  echo; echo "zigcc.exe, builder_tools.zip y code_library_id.txt: archivos propios del proyecto, con su licencia (builder_tools.zip: las herramientas que crean el código del juego). cheats: los trucos opcionales del proyecto, apagados."
  echo; echo "No incluye nada del juego: cada jugador arma las librerías de código por región, $LIBRARIES, con su propia copia del juego. Para crearla, el programa descarga Python y Zig la primera vez (Builder-tools.txt). El cargador de Vulkan y el controlador de OpenGL son los de la tarjeta gráfica."
  echo; echo "Monster Hunter es una marca de la Gran C. Este proyecto no está afiliado, respaldado ni patrocinado por la Gran C ni la Gran N (MH3U-LEGAL.txt)."
} > "$L/Windows.txt"
# (every license file Windows.txt names is there)
for f in MH3U-GPL-3.0 MH3U-ADDITIONAL-TERMS THIRD_PARTY_NOTICES SDL3 DearImGui glslang plume volk VulkanMemoryAllocator \
         Vulkan-Headers fmt xxHash CityHash inih LodePNG bc7enc FSR1 BasisUniversal Zstandard ENet libsecp256k1 HIDAPI Fonts SystemArchives MHGURecomp-MIT MHGU-Relink-MIT \
         LLVM MinGW-w64 Builder-tools MH3U-LEGAL JetBrainsMapleMono-OFL; do
  [ -f "$L/$f.txt" ] || { echo "licenses: $f.txt is missing"; exit 1; }
done
# the short guide at the folder's top (app_native/pc/README.txt, English and Spanish)
cp "$ROOT/app_native/pc/$README" "$D/README.txt"
ls -la "$D"
# PACK=1: the release's zip, MH3U-PC-<version>.zip (app_version.h's MH4U_APP_VERSION): the program's own files, by name (a
# folder the program ran in has its settings, log and user folder too; nothing of the game), and its SHA-256 beside it,
# the one each release publishes (certutil -hashfile MH4U-PC-<version>.zip SHA256)
if [ "${PACK:-0}" = 1 ]; then
  VERSION=$(sed -n 's/^#define MH4U_APP_VERSION "\(.*\)"/\1/p' "$ROOT/app_native/app_version.h" | tr -d '\r')
  [ -n "$VERSION" ] || { echo "zip: no MH4U_APP_VERSION in app_version.h"; exit 1; }
  Z="$APP-PC-$VERSION.zip"
  rm -f "$B/$Z" "$B/$Z.sha256"
  (cd "$B" && "$(cygpath -u "$SYSTEMROOT")/System32/tar.exe" -a -c -f "$Z" "$APP/$APP.exe" "$APP/SDL3.dll" "$APP/fonts/JetBrainsMapleMono-SC.ttf" "$APP/zigcc.exe" \
     "$APP/builder_tools.zip" "$APP/code_library_id.txt" "$APP/README.txt" "$APP/cheats" "$APP/licenses") || { echo "zip: failed"; exit 1; }
  # (what went in: only those, nothing of a game or of a run)
  "$PY" - "$(m "$B/$Z")" "$APP" <<'PY' || exit 1
import sys, zipfile
names = zipfile.ZipFile(sys.argv[1]).namelist()
app = sys.argv[2]
allowed = (f"{app}/{app}.exe", f"{app}/SDL3.dll", f"{app}/fonts/JetBrainsMapleMono-SC.ttf", f"{app}/zigcc.exe", f"{app}/builder_tools.zip", f"{app}/code_library_id.txt",
           f"{app}/README.txt", f"{app}/cheats/", f"{app}/licenses/")
bad = [n for n in names if not n.startswith(allowed) or n.lower().endswith((".cci", ".3ds", ".cia", ".cxi", ".dll.id", ".id", ".ini", ".log",
                                                                           ".bin", ".arc", ".sav", ".key", ".romfs"))
       or ("code_native" in n.lower()) or ("exheader" in n.lower()) or ("sdmc" in n.lower())]
print(f"zip: {len(names)} entries")
if bad:
    print("zip: unexpected entries:", *bad)
    sys.exit(1)
PY
  (cd "$B" && sha256sum "$Z" > "$Z.sha256")
  echo "zip: $B/$Z ($(du -k "$B/$Z" | cut -f1) KB)"; echo "SHA-256: $(cut -d' ' -f1 "$B/$Z.sha256")"
fi
echo "BUILD_PC_DONE $(date +%T)"

#!/usr/bin/env bash
# Compila los efectos de OpenLogic como VST3 de Windows x64.
#   herramientas/efectos.sh <carpeta de salida> [efecto ...]
# En MSYS2 usa g++. En otro sistema, CXX="zig c++ -target x86_64-windows-gnu", con zig en el PATH.
set -e
cd "$(dirname "$0")/.."
sal=${1:?falta la carpeta de salida}; shift || true
CXX=${CXX:-g++}
obj=${OBJ:-$sal/.obj}
mkdir -p "$sal" "$obj"
op="-std=c++17 -O2 -DNDEBUG -DRELEASE -Iefectos -Iefectos/nucleo -Iardour/libs -Iardour/libs/vst3 -Wno-multichar"

# La letra va dentro de cada efecto
if [ ! -f "$obj/fuente.o" ]; then
	{ echo '#include "efecto.hpp"'; echo 'static const uint8_t D[] = {'; xxd -i < ardour/gtk2_ardour/ArdourSans.ttf; echo '};'
	  echo 'const ol::Fuente& ol::fuente_comun () { static const Fuente f (D, sizeof D); return f; }'; } > "$obj/fuente.cpp"
	$CXX $op -c "$obj/fuente.cpp" -o "$obj/fuente.o"
fi
[ "$obj/vst3.o" -nt efectos/nucleo/vst3.cpp ] && [ "$obj/vst3.o" -nt efectos/nucleo/efecto.hpp ] && [ "$obj/vst3.o" -nt efectos/nucleo/wav.hpp ] || $CXX $op -c efectos/nucleo/vst3.cpp -o "$obj/vst3.o"

# zig ya enlaza su biblioteca dentro; con -static haría un archivo .a
case $CXX in zig*) est=;; *) est=-static;; esac

[ $# -gt 0 ] || set -- $(cd efectos && ls *.cpp | sed 's/\.cpp$//')
for e in "$@"; do
	n=$(sed -n 's|.*{ "\([^"]*\)", "Fx.*|\1|p' "efectos/$e.cpp" | tr / -) # I/O se guarda como I-O
	d="$sal/$n.vst3/Contents/x86_64-win"
	mkdir -p "$d"
	$CXX $op -c "efectos/$e.cpp" -o "$obj/$e.o"
	$CXX -shared -s $est "$obj/$e.o" "$obj/vst3.o" "$obj/fuente.o" -o "$d/$n.vst3" -lgdi32 -luser32 -lole32 -luuid -lshell32 -lcomdlg32
	[ "$(head -c 2 "$d/$n.vst3")" = MZ ] || { echo "error: $n no es una DLL"; exit 1; }
	echo "$n: $(($(wc -c < "$d/$n.vst3") / 1024)) KB"
done

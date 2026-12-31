#!/usr/bin/env bash
# Compila los plug-ins VST3 propios, sin OpenLogic. Uso, desde MSYS2 UCRT64 o Git Bash: compilar.sh [es-m ...]
set -euo pipefail
cd "$(dirname "$0")"
[ -d /ucrt64/bin ] && export PATH=/ucrt64/bin:$PATH || export PATH=/d/msys64/ucrt64/bin:$PATH
V=../ardour/libs/vst3; F="-std=c++17 -O2 -Wall -D_USE_MATH_DEFINES -DUNICODE -D_UNICODE -I$V -isystem $V -Wno-multichar -Wno-format"
# PUBLICO=1: para repartir con OpenLogic, sin las tablas ni el nombre de la copia propia. Quedan en build/publico
SAL=build; [ -z "${PUBLICO:-}" ] || { SAL=build/publico; F="$F -DOPENLOGIC_PUBLIC"; }
mkdir -p $SAL
hacer() {
	local nombre=$1 carpeta=$2 destino="$SAL/$1.vst3/Contents/x86_64-win"
	mkdir -p "$destino"
	g++ $F ${3:-} -shared -static -s -o "$destino/$nombre.vst3" "$carpeta"/*.cc comun/vst3.cc comun/view.cc $V/pluginterfaces/base/funknown.cpp \
		-ld2d1 -ldwrite -lole32 -luuid -lgdi32 -luser32
	echo "$destino/$nombre.vst3"
}
[ $# -gt 0 ] || set -- es-m es-p es-e es1 retro-synth klopfgeist test-oscillator efm1 electric-piano clav b3 es2 evoc-ps drum-synth big-dipper
for p in "$@"; do
	case $p in
	es-m) hacer 'ES M' es-m ;;
	es-p) hacer 'ES P' es-p ;;
	es-e) hacer 'ES E' es-e ;;
	es1) hacer 'ES1' es1 ;;
	retro-synth) hacer 'Retro Synth' retro-synth '-O3 -msse4.2 -fno-math-errno -fno-trapping-math -fassociative-math -fno-signed-zeros -freciprocal-math' ;;
	big-dipper) hacer 'Big Dipper' big-dipper ;;
	klopfgeist) hacer 'Klopfgeist' klopfgeist ;;
	test-oscillator) hacer 'Test Oscillator' test-oscillator ;;
	efm1) hacer 'EFM1' efm1 ;;
	electric-piano) hacer 'Vintage Electric Piano' electric-piano ;;
	clav) hacer 'Vintage Clav' clav ;;
	b3) hacer 'Vintage B3' b3 '-O3 -ffast-math' ;;
	es2) hacer 'ES2' es2 '-O3 -msse4.2 -ffast-math' ;;
	evoc-ps) hacer 'EVOC 20 PolySynth' evoc-ps '-O3 -msse4.2 -ffast-math' ;;
	drum-synth) hacer 'Drum Synth' drum-synth ;;
	probador) g++ $F -static -o build/probador.exe comun/probador.cc $V/pluginterfaces/base/funknown.cpp -lole32 -luuid -lgdi32 -luser32 -lwindowscodecs; echo build/probador.exe ;;
	*) echo "No conozco $p" >&2; exit 2 ;;
	esac
done

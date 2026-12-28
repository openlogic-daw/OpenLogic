#!/usr/bin/env bash
# Compila OpenLogic dentro de MSYS2 (UCRT64). Se lanza desde compilar.ps1.
# Uso: compilar.sh <deps|configurar|compilar|reunir> [tareas en paralelo]
set -euo pipefail
paso=$1; tareas=${2:-$(nproc)}
aqui=$(cd "$(dirname "$0")/.." && pwd)
fuente=$aqui/ardour; salida=$aqui/OpenLogic
PRE=mingw-w64-ucrt-x86_64
PAQ="gcc ccache pkgconf python boost glibmm libsndfile curl libarchive liblo taglib vamp-plugin-sdk rubberband libusb fftw flac libogg pangomm cairomm fontconfig aubio libxml2 lrdf libsamplerate libsigc++ lv2 serd sord sratom lilv libwebsockets gettext-tools hidapi libwinpthread"
export USERPROFILE=${USERPROFILE:-$(cygpath -w "$HOME")}
u=$(cygpath -m /ucrt64/bin)
export CC="$u/ccache.exe $u/x86_64-w64-mingw32-gcc.exe" CXX="$u/ccache.exe $u/x86_64-w64-mingw32-g++.exe" CCACHE_DIR=$aqui/.ccache

# lrdf.pc da una ruta de MSYS que el compilador de Windows no entiende
export CPATH=$(cygpath -m /ucrt64/include/raptor2)

# PortAudio propio, con ASIO; va por delante del de MSYS2
pa=$aqui/.terceros/portaudio
export PKG_CONFIG_PATH=$pa/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}

# waf resuelve la unidad virtual a la ruta real, que tiene un espacio y rompe varias reglas
waf() {
	python -c "import os,sys,runpy; os.path.realpath=os.path.abspath; sys.argv=['waf']+sys.argv[1:]; runpy.run_path('waf', run_name='__main__')" "$@"
}

case $paso in
deps)
	pacman -S --needed --noconfirm $(printf "$PRE-%s " $PAQ) perl git ;;
configurar)
	bash "$aqui/herramientas/portaudio.sh" "$pa"
	cd "$fuente"
	waf configure --check-c-compiler=gcc --check-cxx-compiler=gxx --dist-target=mingw --program-name=OpenLogic --prefix="$(cygpath -m "$fuente/build/etapa")" --libdir="$(cygpath -m "$fuente/build/etapa/lib")" --optimize --cxx17 \
		--no-phone-home --no-dr-mingw --with-backends=dummy,portaudio ;;
compilar)
	bash "$aqui/herramientas/portaudio.sh" "$pa"
	cd "$fuente"
	python "$(cygpath -m "$aqui")/herramientas/vst32.py" build/vst32
	waf build -k -j"$tareas" ;;
reunir)
	cd "$fuente"
	# si se abrió mientras compilaba, no se le cambia el programa por debajo
	if ! python -c "import sys; open(sys.argv[1],'r+b').close()" "$(cygpath -m "$salida/bin/OpenLogic.exe")" 2>/dev/null && [ -e "$salida/bin/OpenLogic.exe" ]; then
		echo 'OpenLogic está abierto: ciérralo y vuelve a compilar.' >&2; exit 1
	fi
	waf install > build/instalar.log 2>&1 || { tail -20 build/instalar.log; exit 1; }
	python "$aqui/herramientas/reunir.py" build/etapa "$salida" "$(cygpath -m /ucrt64)" ;;
*) echo "Paso desconocido: $paso" >&2; exit 2 ;;
esac

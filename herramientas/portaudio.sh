#!/usr/bin/env bash
# PortAudio con ASIO: el de MSYS2 viene sin él. Lo llama compilar.sh.
# Uso: portaudio.sh <carpeta de destino>. Solo trabaja si falta o si cambió algo de aquí.
# El SDK de ASIO se usa bajo su licencia GPLv3.
set -euo pipefail
aqui=$(cd "$(dirname "$0")" && pwd)
mkdir -p "${1:?falta la carpeta de destino}"
dest=$(cd "$1" && pwd)
PA=628552cae0e9fefc3d035cc86ad93fa7574928cf
SDK=ASIO-SDK_2.3.5_2026-12-10.zip
SDK_SHA=ef5c3d2d6ce0ee83adfd90dad9fc1c77a7e0e82e46218312ff610919503d8da6

marca=$(cat "$0" "$aqui/portaudio-asio.patch" | sha256sum | cut -d' ' -f1)
if [ "$(cat "$dest/hecho" 2>/dev/null)" = "$marca" ]; then exit 0; fi
echo 'PortAudio con ASIO...'
rm -rf "${dest:?}/src" "${dest:?}/obj" "${dest:?}/include" "${dest:?}/lib"
rm -f "${dest:?}/hecho"
mkdir -p "$dest/src/sdk" "$dest/obj" "$dest/include" "$dest/lib/pkgconfig"

curl -fsSL --retry 3 -o "$dest/src/pa.tar.gz" "https://github.com/PortAudio/portaudio/archive/$PA.tar.gz"
curl -fsSL --retry 3 -o "$dest/src/sdk.zip" "https://download.steinberg.net/sdk_downloads/$SDK"
echo "$SDK_SHA  $dest/src/sdk.zip" | sha256sum -c --quiet
tar -xzf "$dest/src/pa.tar.gz" -C "$dest/src"
python -I -m zipfile -e "$(cygpath -m "$dest/src/sdk.zip")" "$(cygpath -m "$dest/src/sdk")"
pa=$dest/src/portaudio-$PA; sdk=$dest/src/sdk/ASIOSDK
# con repositorio propio: dentro del de OpenLogic, git no aplicaría nada y no avisaría
git init -q "$pa"
git -C "$pa" apply --whitespace=nowarn "$aqui/portaudio-asio.patch"
# fallo conocido del SDK: libera un vector como si fuera un objeto
sed 's/delete lpdrv/delete[] lpdrv/' "$sdk/host/pc/asiolist.cpp" > "$dest/obj/asiolist.cpp"

cd "$dest/obj"
W=$(cygpath -m "$pa"); K=$(cygpath -m "$sdk")
F="-O2 -w -DWIN32 -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -DPAWIN_USE_WDMKS_DEVICE_INFO"
F="$F -DPA_USE_ASIO=1 -DPA_USE_DS=1 -DPA_USE_WMME=1 -DPA_USE_WASAPI=1 -DPA_USE_WDMKS=1"
I=(-I"$W/include" -I"$W/src/common" -I"$W/src/os/win" -I"$W/src/hostapi/dsound" -I"$K" -I"$K/common" -I"$K/host" -I"$K/host/pc")
n=$(nproc)
ls "$W"/src/common/*.c "$W"/src/os/win/*.c "$W"/src/hostapi/{dsound,wmme,wasapi,wdmks}/*.c | grep -v x86_plain | tr '\n' '\0' |
	xargs -0 -P"$n" -n1 gcc $F "${I[@]}" -c
printf '%s\0' "$W"/src/hostapi/asio/{pa_asio,iasiothiscallresolver}.cpp "$K/common/asio.cpp" "$K/host/asiodrivers.cpp" asiolist.cpp |
	xargs -0 -P"$n" -n1 g++ $F -fpermissive "${I[@]}" -c
ar rcs "$dest/lib/libportaudio.a" *.o
cp "$pa"/include/*.h "$dest/include/"
cat > "$dest/lib/pkgconfig/portaudio-2.0.pc" <<P
Name: PortAudio
Description: PortAudio con ASIO, para OpenLogic
Version: 19
Libs: -L$(cygpath -m "$dest/lib") -lportaudio
Cflags: -I$(cygpath -m "$dest/include")
P
echo "$marca" > "$dest/hecho"

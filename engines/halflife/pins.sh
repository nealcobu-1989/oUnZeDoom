# Upstream sources this port builds on (fetched by build_nx2.sh / build_nx1.sh at these exact commits).
XASH_URL=https://github.com/FWGS/xash3d-fwgs.git
XASH_COMMIT=f31b8c3b0cb6290c666222348d8ff2b1ba2f6e26        # 2026-12-10 "engine: client: draw touch controls first in 2D pass"
HLSDK_URL=https://github.com/FWGS/hlsdk-portable.git
HLSDK_VALVE=7ec223cfd29e0c20d8e52927dcc3d0c27d9ca7ac        # branch mobile_hacks, 2026-11-08 (what upstream's Switch build uses for valve)
HLSDK_GEARBOX=57f61df1f7a39abaecad341118cc07b17379d421      # branch opfor, 2026-12-12 (Opposing Force)
HLSDK_BSHIFT=d071f318e6271168efc330c8186f4e8bd5222418       # branch bshift, 2026-11-08 (Blue Shift)
LIBSOLDER_URL=https://github.com/fgsfdsfgs/libsolder.git    # Switch 1 build only
# Engine submodules the Switch builds need (the rest: other platforms and renderers).
XASH_SUBMODULES="3rdparty/mainui 3rdparty/extras/xash-extras 3rdparty/library_suffix 3rdparty/libbacktrace/libbacktrace 3rdparty/mbedtls/mbedtls 3rdparty/opus/opus 3rdparty/libogg/libogg 3rdparty/vorbis/vorbis-src 3rdparty/opusfile/opusfile 3rdparty/mpg123/mpg123 3rdparty/bzip2/bzip2 3rdparty/MultiEmulator"

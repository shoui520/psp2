# Sony Manx WebKit 537.73 (`webkit-361.zip`) provenance

- Upstream: Sony PlayStation Vita published OSS drop for firmware 3.61–3.65 (`https://www.playstation.com/en-us/oss/ps-vita/webkit/`, `webkit-361.zip`)
- Archive: `webkit-361.zip`
- SHA-256: `fc5ffa98e62dfda84f78f109f3ad7b91d3adc07a32ba550f748539854795ec54`
- License: LGPL v2 / LGPL v2.1 / BSD (per-directory `LICENSE-*` and `COPYING.LIB`, plus bundled `Source/WTF/wtf/dtoa/COPYING` and `Source/JavaScriptCore/yarr/` PCRE-derived regex engine)

## Version pinning

- Sony's `webkit-361.zip` and `webkit-367.zip` differ in only one source file (`Source/WebCore/platform/network/manx/ResourceHandleManager.cpp`): the 3.650.011 CEX/TOOL `SceWebKitModule.suprx` binary calls `curl_multi_setopt(CURLMOPT_MAXCONNECTS, 160)` (3.61; 3.67 uses `32`) and skips `CURLMOPT_MAX_TOTAL_CONNECTIONS` (matching `curl 7.24.0 < 7.30.0`).
- Covers Sony's "Internet Browser" OSS disclosures for **WebKit**, **dtoa** (`Source/WTF/wtf/dtoa/`), and **PCRE** (`Source/JavaScriptCore/yarr/`).

## Kept vs omitted

- Kept unmodified from `webkit-361.zip`: `Source/WTF/`, `Source/JavaScriptCore/`, `Source/WebCore/`, `Source/WebKit/manx/`, `Source/WebKit/gyp/`, `Source/WebKit/WebKit.gypi`, `Source/WebKit2/UIProcess/InspectorServer/`, `Source/WebKit2/Platform/`, `Source/WebKit2/gyp/`, `Source/Platform/`, `Source/gyp/`, and `Tools/manx/` (text files only).
- Omitted: `ChangeLog*`, `Examples/`, `ManualTests/`, `PerformanceTests/`, `Websites/`, `WebInspectorUI/`, `ThirdParty/`, `tests/`, non-Manx platform ports (`mac`, `win`, `qt`, `gtk`, `efl`, `blackberry`, `chromium`, `wince`, `orbis`, etc.), IDE project files, and all binary assets.

## Consumer

- `vsh/browsercore/psp2/SceWebKitModule` (`vs0:data/external/webcore/SceWebKitModule.suprx`).

## Pre-generated `DerivedSources_psp2/`

- Taken unmodified (excluding `.dep` makefile dependency files) from Sony's `webkit-367.zip` (SHA-256 `bc56fa2f8ab3f2a9244f501a176e8581d417d9ec37009028f8ce76d7d8dbdbda`), which differs from `webkit-361.zip` in only `Source/WebCore/platform/network/manx/ResourceHandleManager.cpp` (zero IDL/CSS/HTML/JSC generator input changes between 3.61 and 3.67).

# Third-party notices

CoreDeck is MIT licensed. The components below are distributed with it, or used to build it, under their own terms.

## Dear ImGui

[Dear ImGui](https://github.com/ocornut/imgui) is Copyright (c) 2014-2026 Omar Cornut and contributors, licensed under the MIT License. See `extern/imgui/LICENSE.txt`.

## imgui_rich_md

[imgui_rich_md](https://github.com/pthom/imgui_rich_md) renders release notes. It includes [imgui_md](https://github.com/mekhontsev/imgui_md) and uses [MD4C](https://github.com/mity/md4c) for Markdown parsing. All three are MIT licensed. See `assets/Markdown-LICENSE.txt` in the distributed application. The renderer also includes [stb_image](https://github.com/nothings/stb) under its public domain option.

## GLFW

[GLFW](https://github.com/glfw/glfw) is Copyright (c) 2002-2006 Marcus Geelnard and Copyright (c) 2006-2019 Camilla Löwy, licensed under the zlib License. See `extern/glfw/LICENSE.md`.

## nativefiledialog-extended

[nativefiledialog-extended](https://github.com/btzy/nativefiledialog-extended) is Copyright (c) Bernard Teo and contributors, licensed under the zlib License. It is based on [Native File Dialog](https://github.com/mlabbe/nativefiledialog) by Michael Labbe. See `extern/nativefiledialog-extended/LICENSE`.

## reflect-cpp

[reflect-cpp](https://github.com/getml/reflect-cpp) is Copyright (c) 2023-2025 Code17 GmbH, licensed under the MIT License. See `extern/reflect-cpp/LICENSE`.

## miniz

[miniz](https://github.com/richgel999/miniz) reads `.zip` archives and PNG image data. It is Copyright 2013-2014 RAD Game Tools and Valve Software, and Copyright 2010-2014 Rich Geldreich and Tenacious Software LLC, licensed under the MIT License. See `extern/miniz/LICENSE`.

[Sparkle](https://sparkle-project.org/) handles signed updates in supported macOS builds. Its MIT license and bundled third-party notices are included in `CoreDeck.app/Contents/Resources/Sparkle-LICENSE.txt`.

## GNU libintl

[GNU gettext](https://www.gnu.org/software/gettext/) provides `libintl`. The runtime library is Copyright (C) the Free Software Foundation and is licensed under the GNU Lesser General Public License 2.1 or later.

macOS and Windows builds copy this shared library next to CoreDeck when it is not already part of the C runtime. Linux builds use the copy provided by the system.

## JetBrains Mono

[JetBrains Mono](https://github.com/JetBrains/JetBrainsMono) is Copyright (c) JetBrains and contributors and is licensed under the SIL Open Font License 1.1. See `assets/fonts/JetBrainsMono-OFL.txt`.

## Noto Sans CJK

[Noto Sans CJK](https://github.com/notofonts/noto-cjk) is Copyright (c) Adobe and Google and is licensed under the SIL Open Font License 1.1. See `assets/fonts/NotoSansCJK-OFL.txt`.

## Font Awesome Free

[Font Awesome Free](https://github.com/FortAwesome/Font-Awesome) Solid is Copyright (c) Fonticons, Inc. and contributors. The font file `FontAwesome7Free-Solid-900.otf` is licensed under the SIL Open Font License 1.1 and ships in `assets/fonts`.

## sentry-native

Release builds that are configured with a Sentry DSN include [sentry-native](https://github.com/getsentry/sentry-native), Copyright (c) 2019 Sentry and individual contributors, licensed under the MIT License. See `extern/sentry-native/LICENSE`.

Those builds also include its Crashpad backend, [Crashpad](https://chromium.googlesource.com/crashpad/crashpad), which is licensed under the Apache License 2.0. See `extern/sentry-native/external/crashpad/LICENSE`.

## Catch2

[Catch2](https://github.com/catchorg/Catch2) is Copyright (c) Catch2 authors and contributors and is licensed under the Boost Software License 1.0. See `extern/catch2/LICENSE.txt`.

Catch2 is used only to build and run tests. It is not linked into the CoreDeck application.

# Third-party notices

`native-clipboard256.wh.cpp` is derived from **Expanded Clipboard 0.7.5**
by [takattowo](https://github.com/takattowo), distributed through the
[Windhawk mods collection](https://github.com/ramensoftware/windhawk-mods/blob/main/mods/expanded-clipboard.wh.cpp).
The original author attribution is retained in the source metadata.

The collection's [submission policy](https://github.com/ramensoftware/windhawk-mods#submitting-a-new-mod)
states that mods without an explicit license are submitted under MIT.
The local upstream 0.7.5 source does not specify another license.
This repository includes the MIT license and credits both the upstream work
and the local extensions.

[Windhawk](https://github.com/ramensoftware/windhawk) is a separate dependency.
Its engine, UI, compiler, headers and runtime libraries are not redistributed
in this source repository. Obtain the portable distribution from the official
project and retain its original license notices.

Windows system DLLs, Microsoft symbols, clipboard contents and history archives
are not included. The persistence implementation uses private entry points in
one verified `cbdhsvc.dll` build; see README.md for compatibility limits.

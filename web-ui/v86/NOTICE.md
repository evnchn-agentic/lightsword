# Third-party files in this folder

None of these files are covered by this project's MIT licence. All are unmodified.

| File | What it is | Licence | Source |
|---|---|---|---|
| `libv86.js`, `v86.wasm` | v86, a PC emulator | BSD 2-Clause, below | <https://github.com/copy/v86> |
| `seabios.bin`, `vgabios.bin` | SeaBIOS 1.16.2 | [LGPL-3.0](LGPL-3.0.txt), which builds on [GPL-3.0](GPL-3.0.txt) | <https://www.seabios.org/>, [v86's build script](https://github.com/copy/v86/blob/master/bios/fetch-and-build-seabios.sh) |
| `linux.iso` | An older copy of v86's demo Linux image, built by v86's author in June 2018 with Buildroot 2018.08-git (8ac477681f) | Mixed, see next table | v86's demo site; the current one is <https://i.copy.sh/linux.iso> |

Main parts of `linux.iso`, as the running system reports them:

| Part | Licence | Source |
|---|---|---|
| Linux 4.16.13 | [GPL-2.0](GPL-2.0.txt) | <https://cdn.kernel.org/pub/linux/kernel/v4.x/linux-4.16.13.tar.xz> |
| BusyBox 1.28.4 | [GPL-2.0](GPL-2.0.txt) | <https://busybox.net/downloads/busybox-1.28.4.tar.bz2> |
| uClibc-ng 1.0.30 | LGPL-2.1 | <https://downloads.uclibc-ng.org/releases/1.0.30/> |
| Buildroot, which built the image | GPL-2.0 or later | <https://gitlab.com/buildroot.org/buildroot> |

The smaller tools in the image (hexedit, lsof and others) keep their own licences; Buildroot lists licence and source for each package. We did not build this image and do not have its exact configuration.

## v86

```
Copyright (c) 2012, The v86 contributors
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.
2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR
ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
(INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

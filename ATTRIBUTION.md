# LightSword — Attribution & License Checklist

This file tracks all third-party code, projects, and references used in LightSword.
**Must be updated whenever code is borrowed, ported, or adapted.**

## Projects Referenced / Code Extracted

### jart/blink
- **URL**: https://github.com/jart/blink
- **License**: ISC License (permissive, BSD-like)
- **What we use**: Syscall translation layer, errno/flag/signal translation
- **Status**: [x] Cross-compiled for iOS ARM64 (391KB dylib, 638KB .a). Output capture needs work.
- **Key files**:
  - `blink/syscall.c` (5734 lines) — 120+ syscall implementations, main dispatcher
  - `blink/xlat.c` (23K) — `XlatErrno()`, `XlatOpenFlags()`, `XlatSignal()` (host↔Linux translation)
  - `blink/linux.h` (36K) — Linux constants, syscall numbers, flags
  - `blink/vfs.h/c` — VFS abstraction (optional, clean)
  - `blink/fds.h/c` — FD table management
  - `blink/machine.h` — machine state (needs ARM64 replacement)
- **Extraction difficulty**: Moderate — syscall logic is reusable but coupled to x86 register access and guest memory page walks. Need to abstract register extraction and replace CopyFromUser/CopyToUser with direct pointers.
- **Notes**: Created by Justine Tunney. 220KB, zero dependencies. Syscall layer is Linux→POSIX (not Linux→Linux), which is exactly what we need for iOS.

### ish-app/iSH
- **URL**: https://github.com/ish-app/ish
- **License**: Apache 2.0
- **What we use**: Architecture reference for syscall translation on iOS. May extract `kernel/` and `fs/` layers.
- **Status**: [ ] Assessed, not yet extracted
- **Notes**: x86 Linux on iOS via emulation + syscall translation. 450+ syscalls. Syscall handlers are architecture-agnostic.

### copy/v86
- **URL**: https://github.com/copy/v86
- **License**: BSD 2-Clause
- **What we use**: v86 WASM emulator + libv86.js for browser-based Linux demo
- **Status**: [x] Used in web-ui/v86/ (binary distribution, unmodified)
- **Files**: `web-ui/v86/libv86.js`, `web-ui/v86/v86.wasm`. Licence text and sources for everything in that folder: [NOTICE.md](web-ui/v86/NOTICE.md)
- **Notes**: x86-to-WASM JIT, runs Linux in browser. Used for proof-of-concept.

### termux/proot-distro & PRoot
- **URL**: https://github.com/termux/proot-distro, https://proot-me.github.io/
- **License**: GPL-2.0 (PRoot), Apache 2.0 (proot-distro)
- **What we use**: Architecture reference only (ptrace-based ARM64 native syscall interception on Android)
- **Status**: [x] Reference only, no code used
- **Notes**: Proves ARM64-native + syscall interception works. ptrace mechanism not available on iOS.

### DarkSword exploit kit
- **URL**: Public on GitHub (leaked March 2026)
- **License**: N/A (exploit code, no license)
- **What we use**: Future reference for "forget we're jailbroken" phase (iOS 18 kernel r/w)
- **Status**: [ ] Not yet used
- **Notes**: Targets iOS 18.4–18.7. Does NOT bypass PPL/SPTM. Useful for kernel r/w, not for jailbreak.

### Coruna exploit kit
- **URL**: Public (leaked 2026)
- **License**: N/A
- **What we use**: NOT USED — iPad 6 on iOS 17.7.10 is not vulnerable (targets ≤17.2.1)
- **Status**: [x] Dropped

### Linux image for v86 (`web-ui/v86/linux.iso`)
- **URL**: https://i.copy.sh/linux.iso
- **License**: GPL-2.0 (Linux 4.16.13, BusyBox 1.28.4), LGPL-2.1 (uClibc-ng 1.0.30)
- **What we use**: an older copy of v86's demo image, unmodified. Sources: [NOTICE.md](web-ui/v86/NOTICE.md)

## Tools & Libraries Used (unmodified)

### ellekit
- **URL**: https://github.com/tealbathingsuit/ellekit
- **What**: Tweak injection + MSHookFunction on jailbroken iOS
- **License**: MIT
- **Used for**: Injecting LightSword.dylib into WebContent, hooking functions

### palera1n
- **URL**: https://github.com/palera1n/palera1n
- **What**: Jailbreak for A8-A11 devices
- **License**: MIT
- **Used for**: Jailbreaking iPad 6 to enable tweak injection

### SeaBIOS / VGABIOS
- **URL**: https://www.seabios.org/
- **License**: LGPL v3
- **Used for**: BIOS images for v86 emulator (`web-ui/v86/seabios.bin`, `web-ui/v86/vgabios.bin`)

## Checklist for future code additions

When adding code from a new source:
1. [ ] Record the project URL and license in this file
2. [ ] Verify license compatibility (ISC, MIT, BSD, Apache 2.0 = OK; GPL = check copyleft implications)
3. [ ] Note which specific files/functions are used
4. [ ] Add license header or attribution comment in derived source files
5. [ ] Update this file's status checkboxes

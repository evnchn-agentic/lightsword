# Legal Considerations

**We are not lawyers. This is not legal advice. This document describes our understanding of the legal landscape as of April 2026.**

## No exploit code is shipped in this repository

This repository contains **zero vulnerability exploit code**. There are no CVEs implemented, no WebKit exploits, no kernel exploits, no DarkSword or Coruna code. What's here:

- A cross-compiled x86 emulator (jart/blink, ISC license)
- A custom ARM64 ELF loader with syscall translation
- Web UIs, a Python relay, and a JavaScript assembler
- A tweak dylib that uses `mmap(MAP_JIT)` — a documented Apple API

The DarkSword exploit chain is referenced as a **future entry point** to replace the current jailbreak-based development setup. If and when that work happens, it would use publicly available code (already leaked on GitHub since March 2026) and would be developed in a separate repository.

## Legal framing

### What LightSword does (current state)

On a **jailbroken device** (palera1n), LightSword injects a dylib into Safari's WebContent process and uses its existing `cs.allow-jit` entitlement to execute code. This is:

- **User-consented** — the user jailbroke their own device and installed the tweak
- **On user-owned hardware** — no third-party devices are affected
- **Non-persistent** — reboot returns iOS to stock; no system files are modified
- **Using a documented API** — `mmap(MAP_JIT)` is Apple's own JIT mechanism

### What LightSword aims to do (future, with DarkSword)

The future goal is to use DarkSword's WebKit exploit chain to gain code execution inside WebContent on **non-jailbroken** devices running iOS <18.7.7, then use that process's JIT entitlement. This would be:

- **User-initiated** — the user voluntarily visits a webpage
- **Confined to Safari** — no kernel modification, no PPL/SPTM bypass, no OS changes
- **Ephemeral** — close the tab, the code is gone; reboot, the device is pristine
- **Legally distinct from jailbreaking** — no permanent modification to the operating system

### DMCA jailbreak exemption (US)

The US Copyright Office has repeatedly renewed the DMCA exemption for jailbreaking (most recently in 2024), permitting "the circumvention of technological measures on smartphones to allow the device owner to run lawfully obtained software." LightSword's purpose — running Linux utilities on user-owned devices — falls within this exemption.

### Responsible disclosure

- DarkSword's vulnerabilities were publicly disclosed and leaked before this project began
- Apple patched all DarkSword vulnerabilities in iOS 18.7.7 (April 2026)
- This project does not discover, develop, or disclose any new vulnerabilities
- The exploit code (if integrated in the future) would target only devices the owner has chosen not to update

## Distribution considerations

Distributing exploit code carries legal risk regardless of intent. This repository deliberately avoids shipping any exploit code. If DarkSword integration is developed:

- It would live in a **separate, private repository**
- It would use **only publicly available exploit code** (already on GitHub)
- The payload would be **constructive** (Linux environment), not destructive (data theft)
- Users would need to **actively visit a page and consent** — no drive-by execution

## Summary

| Aspect | Status |
|---|---|
| Exploit code in this repo | **None** |
| Vulnerability disclosure | **None** — all referenced CVEs are public and patched |
| User consent | **Required** — user installs tweak (now) or visits page (future) |
| Device modification | **None permanent** — reboot restores stock iOS |
| Legal basis | DMCA jailbreak exemption; user-owned hardware; documented APIs |

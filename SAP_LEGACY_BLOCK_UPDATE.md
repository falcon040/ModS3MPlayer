# SAP legacy final block compatibility
Base: ModS3MPlayer_VS2022_ASAP_POKEY_Phase_Fix.zip.

The supplied Jade.sap (6604 bytes) and Mental_Age.sap (5316 bytes) are mono SAP type B, INIT $04F3, PLAYER $0503. Both have the same final 2240-byte driver, whose inclusive header range $04F3–$0DB4 declares 2242 bytes. ASAP rejected the module; GME warned and skipped the complete final block, producing zero PCM in the two-second baseline. The problem is not the POKEY phase rule.

Both loaders now use a narrow shared compatibility predicate (`third_party/sap_legacy_block.h`): exact type, entry points, block range, available length and FNV-1a 64-bit fingerprint of the shared driver. The final two missing bytes are assumed zero and only actual available bytes are copied, with explicit zero fill within the declared RAM range. The original missing values are unknown. The exception is content-based, not filename-based; other short/changed driver blocks continue through the original error path. No files are rewritten. No other audio or GUI changes. Header added to VS project and filters; no build settings changed.

## Tests performed (Linux GCC)
- 24 ASAP and 24 GME adapter configurations, half-second captures at 44.1/48 kHz, 2x/4x/8x, both bit-depth settings, mock sink: all pass; nonzero audio and four active scopes for both supplied titles.
- 12 native paired cases (two titles, six internal rates), two seconds each: ASAP and GME output each exactly matches a separate reference formed by appending two zero bytes to the input. Negative checks reject extra truncation, changed driver bytes and wrong block/header predicates. Same tests passed with ASAP core and GME Sap_Emu.cpp instrumented by ASan/UBSan (remaining previously compiled GME objects uninstrumented).
- 12-second 1.sap native float and scope hashes at 44.1 kHz/4x match preceding phase-fix logs exactly. Existing internal phase guard regression passes.
- Main/OpenMPT project references and filters and ZIP integrity checked. Native Windows MSVC build, full musical listening tests and exhaustive SAP compatibility remain unverified. Original test music not bundled.

Reproduce with the supplied fixtures using tests/sap_legacy_block_regression.cpp linked against ASAP and existing GME objects; adapter commands follow ASAP_INTEGRATION.md and GME regression source. Logs in tests/sap_legacy_testlogs/.

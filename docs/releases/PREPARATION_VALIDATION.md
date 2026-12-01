# Version 1.4.0 preparation checks

Performed locally on the final source candidate; not GitHub Actions or a native MSVC build.

- All four solution projects present; XML parsed and 1,194 literal file references checked (679 main, 375 OpenMPT, 89 UADE, 51 SidplayFP). Existing project/filter verifier passed. Existing SidplayFP project has no optional `.filters` file.
- Product version 1.4.0 and Windows file version 1.4.0.0 checked against the resource macros. Mismatching tag rejected.
- Both current 35-page PDF references are byte-identical copies of the final previously generated documents.
- Workflow YAML parsed; Bash run blocks passed syntax checks. Redistribution guard rejects absent/false and accepts explicit true.
- Local packaging simulation for both x86/x64 using placeholder test payloads (not executable builds): versioned/stable ZIP aliases identical, notices (including SoXR and DSP) present, SHA256 lists verified, optional example archive absent by default and included only with explicit example approval. No test binaries included in the release candidate.
- Comparison with the input project: existing source files, libraries, solution/project settings, replayer backup and all test evidence unchanged except `player_version.h`. Release preparation changes only metadata, documentation and release tooling. No input files removed.
- No new native Windows build, audible playback regression, GitHub push, tag creation or release publication. The existing rights review remains unresolved.

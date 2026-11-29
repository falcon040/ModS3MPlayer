# MSVC fix 01 – C2059 in uadeconfstructure.h

The screenshot showed C2059 at lines 81 and 137 and subsequent incomplete-struct diagnostics. The three UADE_*_CONFIG macros ended in a semicolon, while each invocation already includes a semicolon. This produced empty member declarations. Remove the final semicolon from each macro. No fields, types or field order change.

Strict Clang C17 header check (Linux, PATH_MAX=4096): the original header failed with extra-semicolon diagnostics; the corrected header passed.

This is a targeted source correction, not a verified Visual Studio build. MSVC and the Windows SDK are not available in the test environment. Existing Linux validation logs are retained; new checks are recorded separately.

Linux Release rebuild: PASS. CTest: 1/1 passed. Extended uadetest (100 repeats): exit 0.

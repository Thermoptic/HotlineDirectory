# Hotline Directory — instructions for Claude Code

**Read `SPEC.md` before starting.** It is the full specification.

## Ground rules
- C++ with plain Win32 API, Unicode, x64, statically linked CRT. No frameworks and no external dependencies.
- The program must be fully portable. All settings go in `HotlineDirectory.ini` next to the exe. No registry use and no AppData.
- The UI language is English.
- Local folders only. There is no network path support.

## How to work
- **Build Phase 1 only** (SPEC.md §2). Then stop and let the owner test on his machine before you start Phase 2.
- Keep the exe small and fast. Do not add features that are not in the spec without asking.
- Check Win32/COM details you are unsure of against Microsoft docs, especially Total Commander's `WM_COPYDATA` "CD" format and Explorer tab handling, before you implement them.
- After each working step, make sure the project still builds with the provided build script.
- The owner speaks Swedish. Explanations to him can be in Swedish, but code, comments and UI are in English.

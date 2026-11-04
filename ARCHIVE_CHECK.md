# Archive verification — 2026-11-04

Source: `D:\Net dev`; all six assignment source trees, Makefiles, launch scripts,
guides, verification harnesses and historical result files are retained.
The seven Python verification harnesses pass Python syntax compilation.

No C compiler is available in PATH or in the project. No C build or network
functional test was rerun for this archive; previous result files remain historical
evidence only. Build first on a machine with GCC/Make as described in README.
HW6/Bai2 requires Linux for the actual fork() implementation. Existing verification
scripts are Windows-specific except the WSL harness, whose distro/mount path must
be adapted to the local machine. Browser profiles, tool installations, binary
outputs and repeated submission ZIP files are excluded.

Follow-up WSL check on 2026-11-04: read-only execution outside the sandbox
successfully listed the existing `docker-desktop` distro. The shell started in
`/mnt/host/d/Mobile/project-archive/staging/network-programming-homework`.
`command -v gcc`, `command -v make` and `command -v clang` returned no paths,
so that existing distro cannot provide the needed compiler/build tools.
No WSL distribution, compiler, package or global configuration was installed or
changed. The initial sandbox E_ACCESSDENIED was an access limitation, not evidence
that WSL was absent.

Generated uploads and Caesar output are preserved separately in a local private
backup, outside this Git tree. account.txt files contain documented synthetic
assignment accounts, not production credentials.

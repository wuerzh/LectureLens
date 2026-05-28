# GitHub Upload Checklist

Recommended repository name: `lecture-lens`

Recommended display name: **LectureLens**

## Upload These Files

```text
.gitattributes
.gitignore
build.ps1
config.ini
GITHUB_UPLOAD_CHECKLIST.md
IMPLEMENTATION_PLAN.md
README.md
SECURITY.md
src/
tests/
```

## Do Not Upload These

```text
dist/
*.exe
```

Reason: let users review the source and build their own `LectureLens.exe`.

## GitHub Repository Description

```text
Portable Windows screen magnifier for lectures, demos, and projector sharing.
```

## Suggested Topics

```text
windows
win32
screen-magnifier
presentation
lecture
accessibility
c
mingw
portable-app
```

## Before Publishing

- [ ] Run `.\build.ps1`.
- [ ] Confirm `dist\LectureLens.exe` builds locally.
- [ ] Confirm `dist\config.ini` is generated/copied locally.
- [ ] Confirm `.gitignore` excludes `dist/` and `*.exe`.
- [ ] Read `SECURITY.md`.
- [ ] Decide whether to add an open-source license.

## License Note

No license file is included yet. Without a license, the default legal state is usually "all rights reserved". If you want others to freely use, modify, or redistribute the project, add a license such as MIT, Apache-2.0, or GPL before publishing.

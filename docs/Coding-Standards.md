# JAC coding standards

## Source file identification

Every new JAC C source file, C header, Makefile and shell script should start with a short identification header. Use the comment syntax appropriate to the file. Keep a shell script's interpreter directive (shebang) on its first line. Desktop entry templates may use the same `#` comment convention.

```c
/*
 * JAC - JSON Automation Console
 *
 * File:        protocol.c
 * Description: JSON request parsing, validation, and field extraction.
 *
 * Author:      Paul Duke
 * Created:     2026-11-30
 * Project:     https://github.com/pduke/JAC
 * License:     MIT
 *
 * SPDX-License-Identifier: MIT
 */
```

- Use the actual filename and a concise description of the module's responsibility.
- Record the original author and credit additional contributors where appropriate.
- Record the original creation date in YYYY-MM-DD format; do not change it during revisions. Dates are local project dates.
- Use the project's MIT license and SPDX identifier for original JAC source. Preserve existing third-party notices and licenses rather than replacing them.
- Keep project versioning centralized; do not maintain separate file version numbers.
- Use Git for revision history, not a manually maintained change log in every source file.
- Preserve original prototype source unchanged.

## Existing files

The first header pass uses November 30, 2026, the local date of the initial Linux development session, for the existing active Linux files.

## Documentation images

Use relative repository paths and descriptive alternative text. Preserve
the original image resolution; control display size in Markdown using
HTML image attributes. The default for photographs and screenshots is
`width="40%" align="right"` with the related prose to the left. For example:

```html
<img src="images/example.webp" alt="Descriptive caption" width="40%" align="right">
```

Place the tag before the related prose. Clear the image flow before an
unrelated section or a wide table or code block where needed. Center a
banner or arrange related screenshots together when that is more readable;
avoid full-width photographs unless their detail requires it. Keep the
original legacy documentation unchanged.

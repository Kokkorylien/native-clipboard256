#pragma once

// build.ps1 supplies an absolute path that is visible to the clipboard service.
// Do not use a package-virtualized AppData directory for the portable runtime.
#ifndef CLIPBOARD_ROOT
#error Run build.ps1 to generate the runtime path configuration.
#endif

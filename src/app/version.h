// The program's release number: the one place it is written. hornet.rc's version block, the update check (D0008) and
// scripts/package.py (the zip's name) read it from here. The release repository the update check reads is
// host/update_check.h's kReleaseRepo (danisandoval/Hornet, named by the owner 2026-12-13). 1.0.0: the owner,
// 2026-12-14; 1.0.1 (the Steam Deck pacing work, PR #21): the owner, 2026-12-16.
// (An include guard, not #pragma once: the resource compiler reads this file too.)
#ifndef HORNET_APP_VERSION_H
#define HORNET_APP_VERSION_H

#define HORNET_VERSION_MAJOR 1
#define HORNET_VERSION_MINOR 0
#define HORNET_VERSION_PATCH 1
#define HORNET_VERSION_TEXT "1.0.1"

#endif

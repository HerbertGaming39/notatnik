#ifndef LESSON_OS_VERSION_H
#define LESSON_OS_VERSION_H

/* Single source of truth for the version. tools/build-iso.sh reads it too. */
#define LESSON_OS_VERSION "2.0.0"

/* Used by the update checker to ask GitHub for the newest release. */
#ifndef LESSON_OS_REPO
#define LESSON_OS_REPO "HerbertGaming39/lesson-os"
#endif

#endif

#ifndef NOTATNIK_VERSION_H
#define NOTATNIK_VERSION_H

/* Single source of truth for the version. tools/build-iso.sh reads it too. */
#define NOTATNIK_VERSION "2.1.0"

/* Used by the update checker to ask GitHub for the newest release. */
#ifndef NOTATNIK_REPO
#define NOTATNIK_REPO "HerbertGaming39/notatnik"
#endif

#endif

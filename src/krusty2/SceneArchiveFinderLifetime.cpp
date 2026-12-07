// SceneArchiveFinderLifetime.cpp
//
// The scene finder's destructor.

#include "SceneArchiveFinder.h"

// Empty: the scene archive stays open.
//! retail-quirk: the destructor leaves the scene archive open -> EMPTY_LIFECYCLE_PROVIDERS.md#complete-body-and-independent-roles
SceneArchiveFinder::~SceneArchiveFinder()
{
}

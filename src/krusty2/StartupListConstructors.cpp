// StartupListConstructors.cpp
//
// The constructors of two lists built at startup: a Parser's pair list and
// the drive list.
#include "Parser.h"
#include "DirectoryList.h"

// The list a Parser keeps its pairs in; no arguments.
ParserList::ParserList()
{
    head = NULL;
}

// The drive list TrackGameMode's constructor allocates.
DriveList::DriveList()
{
    drives = NULL;
    count = 0;
}

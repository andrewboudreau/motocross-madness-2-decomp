// Startup list constructors identified through their actual callers.
// Original TU ownership and the Unknown* class names remain provisional.
#include "Parser.h"
#include "DirectoryList.h"

// The parser member at +4; no arguments.
ParserList::ParserList() {
    head = 0;
}

// The eight-byte drive-list allocation in TrackGameMode.
DriveList::DriveList() {
    drives = 0;
    count = 0;
}

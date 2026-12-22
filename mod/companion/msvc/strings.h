// Stands in for the POSIX header, which Visual Studio does not have.
#pragma once
#include <string.h>
#define strcasecmp _stricmp
#define strncasecmp _strnicmp

#include "version.h"
#include "build_version.h"   // MOD_VERSION, written by build.sh

std::string mod_version() { return MOD_VERSION " (built " __DATE__ " " __TIME__ ")"; }

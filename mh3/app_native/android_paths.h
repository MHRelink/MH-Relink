#pragma once
#include <string>

// Match AppHome for SDL storage paths, including the private copy of the code library.
inline std::string mh3_files(const char* base) {
    std::string path = base ? base : ".";
#ifdef RELINK
    path += "/games/mh3u";
#endif
    return path;
}

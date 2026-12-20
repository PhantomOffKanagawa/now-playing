// Stands in for the panel's store: only counts what was removed.
#pragma once
struct Store { int removed = 0; bool remove(const char *) { removed++; return true; } };
inline Store LittleFS;

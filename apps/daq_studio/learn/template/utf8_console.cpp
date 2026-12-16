// Windows consoles do not use UTF-8 by default; without this, Chinese text is not readable.
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace
{
const BOOL utf8Console = SetConsoleOutputCP(CP_UTF8);
}
#endif

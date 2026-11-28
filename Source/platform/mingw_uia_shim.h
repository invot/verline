#pragma once
#if defined(_WIN32) && defined(__MINGW32__)
#ifndef CaretPosition_Unknown
enum CaretPosition { CaretPosition_Unknown=0, CaretPosition_EndOfLine=1, CaretPosition_BeginningOfLine=2 };
#endif
#endif

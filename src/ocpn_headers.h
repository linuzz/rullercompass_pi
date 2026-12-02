#pragma once

// O header oficial marca DECL_EXP como dllexport. No plugin do Windows os
// símbolos do OpenCPN são importados de opencpn.exe; create_pi continua
// exportado à parte, em navtools_pi.cpp.

#include <wx/list.h>

#if defined(__WXMSW__)
#ifdef DECL_EXP
#undef DECL_EXP
#endif
#define DECL_EXP __declspec(dllimport)
#endif

#include "ocpn_plugin.h"

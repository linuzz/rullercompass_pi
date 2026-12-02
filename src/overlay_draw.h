#pragma once

#include "nav_geometry.h"

#include <wx/colour.h>
#include <wx/dc.h>
#include <wx/font.h>

class wxString;

namespace navtools {

enum class ChartScheme { Day, Dusk, Night };

void DrawOverlayDC(wxDC& dc, const OverlayModel& model, ChartScheme scheme, const wxFont& font);
void DrawOverlayGL(const OverlayModel& model, ChartScheme scheme, const wxFont& font, int width, int height);

}  // namespace navtools

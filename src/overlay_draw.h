#pragma once

#include "nav_geometry.h"
#include "pencil_mark.h"

#include <wx/colour.h>
#include <wx/dc.h>
#include <wx/font.h>

class wxString;

namespace navtools {

enum class ChartScheme { Day, Dusk, Night };

void DrawOverlayDC(wxDC& dc, const OverlayModel& model, ChartScheme scheme, const wxFont& font, double scale = 1.0);
void DrawOverlayGL(const OverlayModel& model, ChartScheme scheme, const wxFont& font, int width, int height, double scale = 1.0);

// Cinza claro do traço a lápis, no esquema do OpenCPN. O tracejado já vem
// partido em `PencilDraw::dashed`, igual no DC e no OpenGL.
void DrawPencilDC(wxDC& dc, const PencilDraw& draw, ChartScheme scheme, const wxFont& font, double scale = 1.0);
void DrawPencilGL(const PencilDraw& draw, ChartScheme scheme, const wxFont& font, int width, int height, double scale = 1.0);

// Retângulo de seleção, em pixels de tela, enquanto o arraste está armado.
void DrawSelectionBoxDC(wxDC& dc, RectD rect, ChartScheme scheme, double scale = 1.0);
void DrawSelectionBoxGL(RectD rect, ChartScheme scheme, int width, int height, double scale = 1.0);

}  // namespace navtools

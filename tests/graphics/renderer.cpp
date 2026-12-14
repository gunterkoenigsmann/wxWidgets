///////////////////////////////////////////////////////////////////////////////
// Name:        tests/graphics/renderer.cpp
// Purpose:     wxRendererNative tests
// Copyright:   (c) 2026 wxWidgets development team
// Licence:     wxWindows licence
///////////////////////////////////////////////////////////////////////////////

#include "testprec.h"

#ifndef WX_PRECOMP
    #include "wx/app.h"
    #include "wx/bitmap.h"
    #include "wx/brush.h"
    #include "wx/dcmemory.h"
    #include "wx/frame.h"
    #include "wx/image.h"
#endif // WX_PRECOMP

#include "wx/renderer.h"
#include "wx/dcclient.h"
#include "wx/dcbuffer.h"
#include "wx/panel.h"
#include "wx/uiaction.h"

#include <cstdlib>

#include "testableframe.h"
#include "testpaint.h"

#ifdef __WXGTK3__
    #include "wx/gtk/private/backend.h"
#endif

// ----------------------------------------------------------------------------
// helpers
// ----------------------------------------------------------------------------

namespace
{

// An unlikely colour, so that "differs from the background" means "was drawn"
// rather than "happens to match the theme".
const wxColour BackgroundColour(255, 0, 255);

// How many pixels of the bitmap are not the background colour.
int CountDrawnPixels(const wxBitmap& bmp)
{
    const wxImage img = bmp.ConvertToImage();

    int count = 0;
    for ( int y = 0; y < img.GetHeight(); ++y )
    {
        for ( int x = 0; x < img.GetWidth(); ++x )
        {
            if ( img.GetRed(x, y)   != BackgroundColour.Red()   ||
                 img.GetGreen(x, y) != BackgroundColour.Green() ||
                 img.GetBlue(x, y)  != BackgroundColour.Blue() )
            {
                ++count;
            }
        }
    }

    return count;
}

} // anonymous namespace

// ----------------------------------------------------------------------------
// tests
// ----------------------------------------------------------------------------

// Every renderer function must put something on the DC.
//
// This is a deliberately weak assertion -- it does not check *what* was drawn,
// which no portable test could -- but it is the one that catches a whole class
// of failure that is otherwise invisible: a drawing call that is replaced by a
// newer API which silently does nothing. That is not hypothetical. Converting
// wxRendererGTK to GTK4's widget-snapshot drawing left DrawPushButton() drawing
// zero pixels, and it compiled, passed the entire suite and passed CI, because
// nothing anywhere looked at the output of wxRendererNative.
TEST_CASE("wxRendererNative::DrawsSomething", "[renderer]")
{
    wxWindow* const win = wxTheApp->GetTopWindow();
    REQUIRE( win );

    wxRendererNative& renderer = wxRendererNative::Get();

    const wxSize size(80, 30);
    const wxRect rect(5, 5, size.x - 10, size.y - 10);

    // Drawn into a fresh bitmap each time, so one function cannot pass on
    // another's output.
    struct DrawFunc
    {
        const char* name;
        void (*draw)(wxRendererNative&, wxWindow*, wxDC&, const wxRect&);
    };

    static const DrawFunc functions[] =
    {
        { "DrawPushButton",
          [](wxRendererNative& r, wxWindow* w, wxDC& dc, const wxRect& rc)
            { r.DrawPushButton(w, dc, rc, 0); } },
        { "DrawComboBox",
          [](wxRendererNative& r, wxWindow* w, wxDC& dc, const wxRect& rc)
            { r.DrawComboBox(w, dc, rc, 0); } },
        { "DrawCheckBox",
          [](wxRendererNative& r, wxWindow* w, wxDC& dc, const wxRect& rc)
            { r.DrawCheckBox(w, dc, rc, 0); } },
        { "DrawTextCtrl",
          [](wxRendererNative& r, wxWindow* w, wxDC& dc, const wxRect& rc)
            { r.DrawTextCtrl(w, dc, rc, 0); } },
        { "DrawItemSelectionRect",
          [](wxRendererNative& r, wxWindow* w, wxDC& dc, const wxRect& rc)
            { r.DrawItemSelectionRect(w, dc, rc, wxCONTROL_SELECTED); } },
        { "DrawHeaderButton",
          [](wxRendererNative& r, wxWindow* w, wxDC& dc, const wxRect& rc)
            { r.DrawHeaderButton(w, dc, rc, 0); } },
    };

    for ( const DrawFunc& f : functions )
    {
        INFO("drawing with " << f.name);

        wxBitmap bmp(size, 32);
        {
            wxMemoryDC dc(bmp);
            dc.SetBackground(wxBrush(BackgroundColour));
            dc.Clear();

            f.draw(renderer, win, dc, rect);
        }

        CHECK( CountDrawnPixels(bmp) > 0 );
    }
}

// Drawing must not leave anything behind in the window it drew into.
//
// Under GTK4 wxRendererGTK draws by parenting a themed widget into the window,
// allocating it to the rectangle being drawn and photographing it. Both halves
// of that leave a trap, and neither is visible in what was drawn:
//
//  - the widget is a real widget inside a real window, so GTK will happily
//    pick it for input, and after the allocation it sits exactly over the
//    rectangle that was just drawn, swallowing that area's clicks;
//  - it also keeps that allocation, and a container which draws all of its
//    children draws this one too, over the window's own contents, until the
//    next layout pass moves it back.
//
// The first of those is what this checks, because it is the one a test can see
// at all. It was found only when every bordered window started drawing its
// border through the renderer and seven unrelated test cases stopped receiving
// their clicks; before that, the fault was present but nothing exercised it.
namespace
{

// A window that draws itself the way a custom control does, from its paint
// handler, so that the click below arrives after a real paint rather than
// after a wxClientDC. That distinction is the whole point: a layout pass
// undoes the misplacement, and yielding for a wxClientDC draw gives it one.
class DrawingPanel : public wxPanel
{
public:
    DrawingPanel(wxWindow* parent)
        : wxPanel(parent, wxID_ANY, wxPoint(0, 0), wxSize(120, 40),
                  wxBORDER_THEME)
    {
        Bind(wxEVT_PAINT, &DrawingPanel::OnPaint, this);
    }

private:
    void OnPaint(wxPaintEvent&)
    {
        wxPaintDC dc(this);
        wxRendererNative::Get().DrawPushButton(this, dc,
                                               wxRect(GetClientSize()), 0);
    }
};

} // anonymous namespace

#if wxUSE_UIACTIONSIMULATOR


TEST_CASE("wxRendererNative::LeavesNoWidgetBehind", "[renderer]")
{
    wxWindow* const parent = wxTheApp->GetTopWindow();
    REQUIRE( parent );

    std::unique_ptr<DrawingPanel> panel(new DrawingPanel(parent));
    panel->Show();
    wxYield();

    EventCounter clicked(panel.get(), wxEVT_LEFT_DOWN);

    const wxSize size = panel->GetClientSize();
    wxUIActionSimulator sim;
    sim.MouseMove(panel->ClientToScreen(wxPoint(size.x / 2, size.y / 2)));
    wxYield();

    // Paint immediately before the click, with nothing in between that would
    // ask for a layout: a layout pass puts the scratch widget back where it
    // belongs and hides the fault.
    panel->Refresh();
    panel->Update();

    sim.MouseClick();
    wxYield();

    CHECK( clicked.GetCount() == 1 );
}

#endif // wxUSE_UIACTIONSIMULATOR

// Several controls drawing through the renderer in one window must all draw.
//
// One did not catch either fault this file is about. The scratch widget the
// GTK4 renderer photographs is one per process: parented into the control
// being drawn, it is pulled out of the last one by the next, and every control
// after the first draws nothing at all -- while the whole suite stays green,
// because nothing else looks at what was drawn. See testpaint.h.
TEST_CASE("wxRendererNative::EveryControlDraws", "[renderer]")
{
    // The check reads the pixels back from the screen, which is not something
    // a client may do under Wayland -- see tests/graphics/screendc.cpp.
#ifdef __WXGTK3__
    if ( wxGTKImpl::IsWayland(nullptr) )
        return;
#endif

    if ( !wxTestCanReadScreen() )
    {
        WARN("Skipping: wxScreenDC cannot read the screen on this platform.");
        return;
    }

    wxWindow* const parent = wxTheApp->GetTopWindow();
    REQUIRE( parent );

    // Four of them, because the fault this guards against needs more than one
    // and showed up at the second.
    std::unique_ptr<DrawingPanel> panels[4];
    for ( int i = 0; i < 4; ++i )
    {
        panels[i].reset(new DrawingPanel(parent));
        panels[i]->SetSize(wxRect(0, i * 50, 120, 40));
        panels[i]->Show();
    }

    parent->Update();
    wxYield();

    for ( int i = 0; i < 4; ++i )
    {
        INFO("panel " << i);

        // A window that draws nothing shows its parent's flat background, so
        // its capture is one colour; a push button is not.
        CHECK_WINDOW_PAINTS( panels[i].get() );
    }
}

// In right-to-left layout a wxDC is mirrored, but what the renderer draws is
// a picture of a native control, and has to look the way the native toolkit
// draws that control for right-to-left text: a check mark is never mirrored,
// while an expander arrow pointing at the collapsed item's text is.
//
// Only for GTK+ 3 and later: the GTK+ 2 wxMemoryDC does not mirror at all.
#ifdef __WXGTK3__

namespace
{

// The sum of absolute differences of all channels of two images of the same
// size, after mirroring the second one horizontally if asked to.
long ImageDistance(const wxImage& a, const wxImage& b, bool mirrorB)
{
    const wxImage other = mirrorB ? b.Mirror(true) : b;

    long dist = 0;
    for ( int y = 0; y < a.GetHeight(); ++y )
    {
        for ( int x = 0; x < a.GetWidth(); ++x )
        {
            dist += std::abs(a.GetRed(x, y)   - other.GetRed(x, y)) +
                    std::abs(a.GetGreen(x, y) - other.GetGreen(x, y)) +
                    std::abs(a.GetBlue(x, y)  - other.GetBlue(x, y));
        }
    }

    return dist;
}

wxImage DrawInLayout(wxLayoutDirection dir,
                     void (*draw)(wxWindow*, wxDC&, const wxRect&))
{
    wxWindow* const win = wxTheApp->GetTopWindow();

    // Even sizes, so that whatever is centred in the bitmap is centred
    // exactly and its mirror image covers the same pixels.
    wxBitmap bmp(wxSize(40, 40), 32);
    {
        wxMemoryDC dc(bmp);
        dc.SetBackground(wxBrush(BackgroundColour));
        dc.Clear();
        dc.SetLayoutDirection(dir);
        draw(win, dc, wxRect(0, 0, 40, 40));
    }

    return bmp.ConvertToImage();
}

// Checks whether the right-to-left picture is the left-to-right one as it is
// or mirrored, by which of the two it is closer to. Two distances rather than
// one threshold: a threshold would have to tell "drawn as expected" from
// "drawn the other way round" and from "drawn at all" all at once.
void CheckRTLPicture(void (*draw)(wxWindow*, wxDC&, const wxRect&),
                     bool expectMirrored)
{
    const wxImage ltr = DrawInLayout(wxLayout_LeftToRight, draw);
    const wxImage rtl = DrawInLayout(wxLayout_RightToLeft, draw);

    // The control: if the picture is the same as its own mirror image, this
    // test cannot tell anything apart.
    const long asymmetry = ImageDistance(ltr, ltr, true);
    INFO("asymmetry of the left-to-right picture: " << asymmetry);
    REQUIRE( asymmetry > 0 );

    const long toSame = ImageDistance(rtl, ltr, false);
    const long toMirror = ImageDistance(rtl, ltr, true);
    INFO("distance to the same picture: " << toSame
         << ", to its mirror image: " << toMirror);

    if ( expectMirrored )
        CHECK( toMirror < toSame );
    else
        CHECK( toSame < toMirror );
}

} // anonymous namespace

TEST_CASE("wxRendererNative::RTL", "[renderer][rtl]")
{
    SECTION("Check mark is not mirrored")
    {
        CheckRTLPicture([](wxWindow* w, wxDC& dc, const wxRect& rc)
            { wxRendererNative::Get().DrawCheckBox(w, dc, rc,
                                                   wxCONTROL_CHECKED); },
            false);
    }

    SECTION("Collapsed expander points the other way")
    {
        CheckRTLPicture([](wxWindow* w, wxDC& dc, const wxRect& rc)
            { wxRendererNative::Get().DrawTreeItemButton(w, dc, rc, 0); },
            true);
    }
}

#endif // __WXGTK3__

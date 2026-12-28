///////////////////////////////////////////////////////////////////////////////
// Name:        tests/controls/frametest.cpp
// Purpose:     wxFrame  unit test
// Author:      Steven Lamerton
// Created:     2010-07-10
// Copyright:   (c) 2010 Steven Lamerton
///////////////////////////////////////////////////////////////////////////////

#include "testprec.h"


#ifndef WX_PRECOMP
    #include "wx/app.h"
    #include "wx/frame.h"
#endif // WX_PRECOMP

#include "testableframe.h"

#if defined(__WXGTK4__) && wxUSE_STATUSBAR && wxUSE_TOOLBAR
    #include "wx/artprov.h"
    #include "wx/statusbr.h"
    #include "wx/toolbar.h"

    #include "wx/gtk/private/wrapgtk.h"

    #include "waitfor.h"

    #include "wx/notebook.h"
    #include "wx/panel.h"
    #include "wx/uiaction.h"

    #include <functional>
#endif

class FrameTestCase
{
public:
    FrameTestCase();
    ~FrameTestCase();

protected:
    wxFrame *m_frame;

    wxDECLARE_NO_COPY_CLASS(FrameTestCase);
};

FrameTestCase::FrameTestCase()
{
    m_frame = new wxFrame(nullptr, wxID_ANY, "test frame");
    m_frame->Show();
}

FrameTestCase::~FrameTestCase()
{
    m_frame->Destroy();
}

TEST_CASE_METHOD(FrameTestCase, "Frame::Iconize", "[frame]")
{
#ifdef __WXMSW__
    EventCounter iconize(m_frame, wxEVT_ICONIZE);

    m_frame->Iconize();
    m_frame->Iconize(false);

    CHECK(iconize.GetCount() == 2);
#endif
}

TEST_CASE_METHOD(FrameTestCase, "Frame::Close", "[frame]")
{
    EventCounter close(m_frame, wxEVT_CLOSE_WINDOW);

    m_frame->Close();

    CHECK(close.GetCount() == 1);
}

#if defined(__WXGTK4__) && wxUSE_STATUSBAR && wxUSE_TOOLBAR

TEST_CASE_METHOD(FrameTestCase, "Frame::Bars", "[frame][gtk]")
{
    // Create the status bar first, as it must stay the last one nevertheless.
    wxStatusBar* const statusBar = m_frame->CreateStatusBar();

    long style = 0;
    SECTION("Top") { style = wxTB_HORIZONTAL; }
    SECTION("Bottom") { style = wxTB_BOTTOM; }
    SECTION("Left") { style = wxTB_LEFT; }
    SECTION("Right") { style = wxTB_RIGHT; }

    wxToolBar* const toolBar = m_frame->CreateToolBar(style);
    toolBar->AddTool(wxID_ANY, "Tool", wxArtProvider::GetBitmap(wxART_NEW));
    toolBar->Realize();

    m_frame->SetSize(400, 300);

    GtkWidget* const top = m_frame->GetHandle();
    const auto rectOf = [top](wxWindow* win)
    {
        graphene_rect_t r = GRAPHENE_RECT_INIT(0, 0, 0, 0);
        if ( !gtk_widget_compute_bounds(win->GetHandle(), top, &r) )
            return wxRect();
        return wxRect(int(r.origin.x), int(r.origin.y),
                      int(r.size.width), int(r.size.height));
    };

    REQUIRE( WaitFor("layout", [&]()
        {
            return rectOf(toolBar).width > 0 && rectOf(statusBar).width > 300;
        }, 1000) );

    const wxRect tool = rectOf(toolBar);
    const wxRect status = rectOf(statusBar);
    INFO("Tool bar at " << tool.x << "," << tool.y << " "
            << tool.width << "x" << tool.height
            << ", status bar at " << status.x << "," << status.y << " "
            << status.width << "x" << status.height);

    CHECK( tool.GetBottom() < status.y );
    CHECK( status.x == 0 );

    if ( style == wxTB_BOTTOM )
        CHECK( tool.y > 100 );
    else
        CHECK( tool.y == 0 );

    if ( style == wxTB_RIGHT )
        CHECK( tool.x > 200 );
    else
        CHECK( tool.x == 0 );
}

TEST_CASE_METHOD(FrameTestCase, "ToolBar::ChangeTool", "[toolbar][gtk]")
{
    const wxBitmap bmp = wxArtProvider::GetBitmap(wxART_NEW);

    wxToolBar* const toolBar = m_frame->CreateToolBar();
    toolBar->AddTool(1, "Dropdown", bmp, "old", wxITEM_DROPDOWN);
    toolBar->AddTool(2, "Disabled", bmp);
    toolBar->Realize();

    // Return the first widget satisfying the predicate, depth first.
    const std::function<GtkWidget* (GtkWidget*,
                                    const std::function<bool (GtkWidget*)>&)>
        find = [&find](GtkWidget* widget,
                       const std::function<bool (GtkWidget*)>& pred)
    {
        if ( pred(widget) )
            return widget;

        for ( GtkWidget* child = gtk_widget_get_first_child(widget);
              child;
              child = gtk_widget_get_next_sibling(child) )
        {
            if ( GtkWidget* const found = find(child, pred) )
                return found;
        }

        return static_cast<GtkWidget*>(nullptr);
    };

    const auto findWithTip = [&](const char* tip)
    {
        return find(toolBar->GetHandle(), [tip](GtkWidget* widget)
        {
            return g_strcmp0(gtk_widget_get_tooltip_text(widget), tip) == 0;
        });
    };

    // The new tooltip replaces the old one, instead of just adding to it.
    CHECK( findWithTip("old") );
    toolBar->SetToolShortHelp(1, "new");
    CHECK( findWithTip("new") );
    CHECK( !findWithTip("old") );

    // The tool which is disabled already must show the new bitmap.
    toolBar->SetToolShortHelp(2, "disabled");
    toolBar->EnableTool(2, false);
    const auto shown = [&]()
    {
        GtkWidget* const image = find(findWithTip("disabled"),
            [](GtkWidget* widget) { return GTK_IS_IMAGE(widget) != 0; });
        return image ? gtk_image_get_paintable(GTK_IMAGE(image)) : nullptr;
    };

    GdkPaintable* const old = shown();
    toolBar->SetToolDisabledBitmap(2, wxArtProvider::GetBitmap(wxART_ERROR));
    CHECK( shown() != old );
}

TEST_CASE_METHOD(FrameTestCase, "Frame::PointerOverChildren", "[frame][gtk]")
{
#if wxUSE_UIACTIONSIMULATOR
    if ( !EnableUITests() )
        return;

    // Windows which GTK places rather than wx: the frame's own bars and a
    // notebook's page.
    wxToolBar* const toolBar = m_frame->CreateToolBar();
    toolBar->AddTool(1, "Tool", wxArtProvider::GetBitmap(wxART_NEW));
    toolBar->Realize();
    wxStatusBar* const statusBar = m_frame->CreateStatusBar();
    wxNotebook* const notebook = new wxNotebook(m_frame, wxID_ANY);
    wxPanel* const page = new wxPanel(notebook);
    notebook->AddPage(page, "Page");
    m_frame->SendSizeEvent();

    GtkWidget* const tool = gtk_widget_get_first_child(toolBar->GetHandle());
    REQUIRE( tool );
    graphene_rect_t bounds = GRAPHENE_RECT_INIT(0, 0, 0, 0);
    REQUIRE( WaitFor("layout", [&]()
        {
            return page->GetSize().y > 0 &&
                   gtk_widget_compute_bounds(tool, toolBar->GetHandle(),
                                             &bounds) &&
                   bounds.size.width > 0;
        }) );

    wxUIActionSimulator sim;

    // Moving the pointer to where ClientToScreen() says a point is must put
    // it over that point.
    for ( wxWindow* const win : { static_cast<wxWindow*>(statusBar),
                                  static_cast<wxWindow*>(page) } )
    {
        INFO(win->GetClassInfo()->GetClassName());

        wxPoint where(-1, -1);
        const auto onMotion = [&](wxMouseEvent& event)
        {
            where = event.GetPosition();
            event.Skip();
        };
        win->Bind(wxEVT_MOTION, onMotion);

        const wxPoint pt(10, 5);
        sim.MouseMove(win->ClientToScreen(pt));
        WaitFor("motion", [&]() { return where == pt; });
        CHECK( where == pt );

        win->Unbind(wxEVT_MOTION, onMotion);
    }

    // The toolbar draws nothing itself: check that the tool sees the pointer.
    int entered = 0;
    m_frame->Bind(wxEVT_TOOL_ENTER, [&](wxCommandEvent& event)
    {
        if ( event.GetSelection() == 1 )
            entered++;
    });

    sim.MouseMove(toolBar->ClientToScreen(wxPoint(
        int(bounds.origin.x + bounds.size.width / 2),
        int(bounds.origin.y + bounds.size.height / 2))));
    CHECK( WaitFor("pointer over the tool", [&]() { return entered > 0; }) );
#endif // wxUSE_UIACTIONSIMULATOR
}

TEST_CASE("ToolBar::DeleteUnderPointer", "[toolbar][gtk]")
{
#if wxUSE_UIACTIONSIMULATOR
    if ( !EnableUITests() )
        return;

    wxWindow* const parent = wxTheApp->GetTopWindow();
    wxToolBar* const toolBar = new wxToolBar(parent, wxID_ANY,
                                             wxPoint(0, 0), wxSize(300, 40));
    toolBar->AddTool(1, "Tool", wxArtProvider::GetBitmap(wxART_NEW));
    toolBar->Realize();

    struct ToolEnterCounter
    {
        void OnEnter(wxCommandEvent& event)
        {
            if ( event.GetSelection() == 1 )
                entered++;
            else
                left++;
        }

        int entered = 0;
        int left = 0;
    } counter;
    parent->Bind(wxEVT_TOOL_ENTER, &ToolEnterCounter::OnEnter, &counter);

    // The toolbar's only tool is its first child.
    GtkWidget* const tool = gtk_widget_get_first_child(toolBar->GetHandle());
    REQUIRE( tool );
    graphene_rect_t bounds = GRAPHENE_RECT_INIT(0, 0, 0, 0);
    REQUIRE( WaitFor("tool layout", [&]()
        {
            return gtk_widget_compute_bounds(tool, toolBar->GetHandle(),
                                             &bounds) &&
                   bounds.size.width > 0;
        }) );

    wxUIActionSimulator sim;
    sim.MouseMove(toolBar->ClientToScreen(wxPoint(
        int(bounds.origin.x + bounds.size.width / 2),
        int(bounds.origin.y + bounds.size.height / 2))));

    // The control: the pointer really is over the tool.
    const bool entered = WaitFor("pointer over the tool",
                                 [&]() { return counter.entered > 0; });
    if ( entered )
    {
        // GTK reports the pointer leaving the tool while the toolbar is being
        // destroyed, after the tool itself is gone.
        counter.left = 0;
        delete toolBar;
        wxYield();
    }
    else
    {
        delete toolBar;
    }

    parent->Unbind(wxEVT_TOOL_ENTER, &ToolEnterCounter::OnEnter, &counter);

    REQUIRE( entered );
    CHECK( counter.left == 0 );
#endif // wxUSE_UIACTIONSIMULATOR
}

#endif // __WXGTK4__ && wxUSE_STATUSBAR && wxUSE_TOOLBAR

#if wxUSE_MINIFRAME

#include "wx/dcclient.h"
#include "wx/minifram.h"
#include "wx/stopwatch.h"

// A mini frame draws its own decorations around its contents, and the
// contents must be painted too.
TEST_CASE("MiniFrame::PaintsContents", "[frame]")
{
    std::unique_ptr<wxMiniFrame> frame(new wxMiniFrame
        (
            wxTheApp->GetTopWindow(), wxID_ANY, "Mini",
            wxPoint(50, 50), wxSize(200, 150),
            wxCAPTION | wxRESIZE_BORDER | wxCLOSE_BOX
        ));
    wxWindow* const child = new wxWindow(frame.get(), wxID_ANY);

    int painted = 0;
    child->Bind(wxEVT_PAINT, [&](wxPaintEvent&)
        {
            wxPaintDC dc(child);
            ++painted;
        });

    frame->Show();

    wxStopWatch sw;
    while ( !painted && sw.Time() < 2000 )
    {
        wxYield();
        wxMilliSleep(5);
    }

    CHECK( painted > 0 );
}

#endif // wxUSE_MINIFRAME

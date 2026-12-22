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

#endif // __WXGTK4__ && wxUSE_STATUSBAR && wxUSE_TOOLBAR

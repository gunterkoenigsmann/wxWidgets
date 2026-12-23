///////////////////////////////////////////////////////////////////////////////
// Name:        tests/controls/buttontest.cpp
// Purpose:     wxButton unit test
// Author:      Steven Lamerton
// Created:     2010-06-21
// Copyright:   (c) 2010 Steven Lamerton
///////////////////////////////////////////////////////////////////////////////

#include "testprec.h"

#include <memory>

#if wxUSE_BUTTON


#ifndef WX_PRECOMP
    #include "wx/app.h"
    #include "wx/button.h"
#endif // WX_PRECOMP

#include "testableframe.h"
#include "wx/uiaction.h"
#include "wx/artprov.h"

// Get operator<<(wxSize) so that wxSize values are shown correctly in case of
// a failure of a CHECK() involving them.
#include "asserthelper.h"
#include "waitfor.h"

#ifdef __WXGTK4__
    #include "wx/bmpbuttn.h"
    #include "wx/dcmemory.h"
    #include "wx/tglbtn.h"

    #include "wx/gtk/private/wrapgtk.h"
#endif // __WXGTK4__

class ButtonTestCase
{
public:
    ButtonTestCase();

protected:
    std::unique_ptr<wxButton> m_button;

    wxDECLARE_NO_COPY_CLASS(ButtonTestCase);
};

ButtonTestCase::ButtonTestCase()
{
    //We use wxTheApp->GetTopWindow() as there is only a single testable frame
    //so it will always be returned
    m_button = make_unique<wxButton>(wxTheApp->GetTopWindow(), wxID_ANY,
                                     "wxButton");
}


#if wxUSE_UIACTIONSIMULATOR

TEST_CASE_METHOD(ButtonTestCase, "Button::Click", "[button]")
{
    if ( !EnableUITests() )
        return;

    //We use the internal class EventCounter which handles connecting and
    //disconnecting the control to the wxTestableFrame
    EventCounter clicked(m_button.get(), wxEVT_BUTTON);

    wxUIActionSimulator sim;

    //We move in slightly to account for window decorations, we need to yield
    //after every wxUIActionSimulator action to keep everything working in GTK
    sim.MouseMove(m_button->GetScreenPosition() + wxPoint(10, 10));
    wxYield();

    sim.MouseClick();

    // At least under wxMSW calling wxYield() just once doesn't always work, so
    // try for a while.
    WaitFor("button to be clicked", [&]() { return clicked.GetCount() != 0; });

    CHECK( clicked.GetCount() == 1 );
}

TEST_CASE_METHOD(ButtonTestCase, "Button::Disabled", "[button]")
{
    if ( !EnableUITests() )
        return;

    wxUIActionSimulator sim;

    // In this test we disable the button and check events are not sent and we
    // do it once by disabling the previously enabled button and once by
    // creating the button in the disabled state.
    SECTION("Disable after creation")
    {
        m_button->Disable();
    }

    SECTION("Create disabled")
    {
        m_button = make_unique<wxButton>();
        m_button->Disable();
        m_button->Create(wxTheApp->GetTopWindow(), wxID_ANY, "wxButton");
    }

    EventCounter clicked(m_button.get(), wxEVT_BUTTON);

    sim.MouseMove(m_button->GetScreenPosition() + wxPoint(10, 10));
    wxYield();

    sim.MouseClick();
    wxYield();

    CHECK( clicked.GetCount() == 0 );
}

#endif // wxUSE_UIACTIONSIMULATOR

TEST_CASE_METHOD(ButtonTestCase, "Button::Auth", "[button]")
{
    //Some functions only work on specific operating system versions, for
    //this we need a runtime check
    int major = 0;

    if(wxGetOsVersion(&major) != wxOS_WINDOWS_NT || major < 6)
        return;

    //We are running Windows Vista or newer
    CHECK(!m_button->GetAuthNeeded());

    m_button->SetAuthNeeded();

    CHECK(m_button->GetAuthNeeded());

    //We test both states
    m_button->SetAuthNeeded(false);

    CHECK(!m_button->GetAuthNeeded());
}

TEST_CASE_METHOD(ButtonTestCase, "Button::BitmapMargins", "[button]")
{
    //Some functions only work on specific platforms in which case we can use
    //a preprocessor check
#ifdef __WXMSW__
    //We must set a bitmap before we can set its margins, when writing unit
    //tests it is easiest to use an image from wxArtProvider
    m_button->SetBitmap(wxArtProvider::GetIcon(wxART_INFORMATION, wxART_OTHER,
                                               wxSize(32, 32)));

    m_button->SetBitmapMargins(15, 15);

    CHECK( m_button->GetBitmapMargins() == wxSize(15, 15) );

    m_button->SetBitmapMargins(wxSize(20, 20));

    CHECK( m_button->GetBitmapMargins() == wxSize(20, 20) );
#endif
}

TEST_CASE_METHOD(ButtonTestCase, "Button::Bitmap", "[button]")
{
    //We start with no bitmaps
    CHECK(!m_button->GetBitmap().IsOk());

    // Some bitmap, doesn't really matter which.
    const wxBitmap bmp = wxArtProvider::GetBitmap(wxART_INFORMATION);

    m_button->SetBitmap(bmp);

    CHECK(m_button->GetBitmap().IsOk());

    // The call above shouldn't affect any other bitmaps as returned by the API
    // even though the same (normal) bitmap does appear for all the states.
    CHECK( !m_button->GetBitmapCurrent().IsOk() );
    CHECK( !m_button->GetBitmapDisabled().IsOk() );
    CHECK( !m_button->GetBitmapFocus().IsOk() );
    CHECK( !m_button->GetBitmapPressed().IsOk() );

    // Do set one of the bitmaps now.
    m_button->SetBitmapPressed(wxArtProvider::GetBitmap(wxART_ERROR));
    CHECK( m_button->GetBitmapPressed().IsOk() );

    // Check that resetting the button label doesn't result in problems when
    // updating the bitmap later, as it used to be the case in wxGTK (#18898).
    m_button->SetLabel(wxString());
    CHECK_NOTHROW( m_button->Disable() );

    wxButton* button = new wxButton(m_button->GetParent(), wxID_ANY, "a");
    button->SetLabel("");
    CHECK_NOTHROW(button->SetBitmap(bmp));
    delete button;

    // Also check that setting an invalid bitmap doesn't do anything untoward,
    // such as crashing, as it used to do in wxOSX (#19257).
    CHECK_NOTHROW( m_button->SetBitmapPressed(wxNullBitmap) );
    CHECK( !m_button->GetBitmapPressed().IsOk() );
}

#ifdef __WXGTK4__

namespace
{

// Return the label found inside this widget, null if there is none.
GtkWidget* FindLabel(GtkWidget* widget)
{
    if ( GTK_IS_LABEL(widget) )
        return widget;

    for ( GtkWidget* child = gtk_widget_get_first_child(widget);
          child;
          child = gtk_widget_get_next_sibling(child) )
    {
        if ( GtkWidget* const label = FindLabel(child) )
            return label;
    }

    return nullptr;
}

} // anonymous namespace

TEST_CASE_METHOD(ButtonTestCase, "Button::BitmapKeepsMnemonic",
                 "[button][gtk]")
{
    m_button->SetLabel("&Save");

    const auto shown = [this]()
    {
        GtkWidget* const label = FindLabel(m_button->GetHandle());
        return label ? wxString::FromUTF8(gtk_label_get_text(GTK_LABEL(label)))
                     : wxString("no label");
    };

    CHECK( shown() == "Save" );

    m_button->SetBitmap(wxArtProvider::GetBitmap(wxART_INFORMATION));
    CHECK( shown() == "Save" );

    m_button->SetBitmap(wxNullBitmap);
    CHECK( shown() == "Save" );
}

#if wxUSE_UIACTIONSIMULATOR

TEST_CASE("Button::StateBitmapsShown", "[button][gtk]")
{
    if ( !EnableUITests() )
        return;

    const auto solid = [](const wxColour& colour)
    {
        wxBitmap bmp(24, 24);
        wxMemoryDC dc(bmp);
        dc.SetBackground(colour);
        dc.Clear();
        return bmp;
    };

    wxWindow* const parent = wxTheApp->GetTopWindow();

    std::unique_ptr<wxAnyButton> button;
    bool isToggle = false;
    SECTION("Button")
    {
        button.reset(new wxBitmapButton(parent, wxID_ANY, solid(*wxRED),
                                        wxPoint(10, 10), wxSize(80, 60)));
    }
    SECTION("Toggle button")
    {
        button.reset(new wxBitmapToggleButton(parent, wxID_ANY, solid(*wxRED),
                                              wxPoint(10, 10), wxSize(80, 60)));
        isToggle = true;
    }

    button->SetBitmapPressed(solid(*wxGREEN));
    button->SetBitmapCurrent(solid(*wxBLUE));

    // The colour GTK draws in the middle of the button.
    const auto shown = [&button]()
    {
        GtkWidget* const widget = button->GetHandle();
        const int w = gtk_widget_get_width(widget);
        const int h = gtk_widget_get_height(widget);

        GdkPaintable* const paintable = gtk_widget_paintable_new(widget);
        GtkSnapshot* const snapshot = gtk_snapshot_new();
        gdk_paintable_snapshot(paintable, snapshot, w, h);
        g_object_unref(paintable);

        GskRenderNode* const node = gtk_snapshot_free_to_node(snapshot);
        if ( !node )
            return wxColour();

        cairo_surface_t* const image =
            cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1, 1);
        cairo_t* const cr = cairo_create(image);
        cairo_translate(cr, -w / 2, -h / 2);
        gsk_render_node_draw(node, cr);
        cairo_destroy(cr);
        gsk_render_node_unref(node);

        cairo_surface_flush(image);
        const guint32 pixel = *reinterpret_cast<const guint32*>(
            cairo_image_surface_get_data(image));
        cairo_surface_destroy(image);

        return wxColour((pixel >> 16) & 0xff,
                        (pixel >> 8) & 0xff,
                        pixel & 0xff);
    };

    wxUIActionSimulator sim;
    sim.MouseMove(parent->ClientToScreen(wxPoint(200, 200)));
    CHECK( WaitFor("normal bitmap", [&]() { return shown() == *wxRED; }) );

    sim.MouseMove(button->ClientToScreen(wxPoint(40, 30)));
    CHECK( WaitFor("current bitmap", [&]() { return shown() == *wxBLUE; }) );

    sim.MouseDown();
    CHECK( WaitFor("pressed bitmap", [&]() { return shown() == *wxGREEN; }) );

    sim.MouseUp();
    CHECK( WaitFor("released", [&]() { return shown() == *wxBLUE; }) );

    // A button which is toggled on is still pressed.
    sim.MouseMove(parent->ClientToScreen(wxPoint(200, 200)));
    CHECK( WaitFor("mouse gone", [&]()
        {
            return shown() == (isToggle ? *wxGREEN : *wxRED);
        }) );
}

#endif // wxUSE_UIACTIONSIMULATOR

#endif // __WXGTK4__

#endif //wxUSE_BUTTON

///////////////////////////////////////////////////////////////////////////////
// Name:        tests/controls/notebooktest.cpp
// Purpose:     wxNotebook unit test
// Author:      Steven Lamerton
// Created:     2010-07-02
// Copyright:   (c) 2010 Steven Lamerton
///////////////////////////////////////////////////////////////////////////////

#include "testprec.h"

#if wxUSE_NOTEBOOK


#ifndef WX_PRECOMP
    #include "wx/app.h"
    #include "wx/panel.h"
    #include "wx/stattext.h"
    #include "wx/textctrl.h"
#endif // WX_PRECOMP

#include "wx/notebook.h"

#include "asserthelper.h"
#include "bookctrlbasetest.h"
#include "testableframe.h"

#include <memory>

class NotebookTestCase : public BookCtrlBaseTestCase
{
public:
    NotebookTestCase();

    void OnPageChanged(wxNotebookEvent&) { m_numPageChanges++; }

protected:
    virtual wxBookCtrlBase *GetBase() const override
    { return m_notebook.get(); }

    virtual wxEventType GetChangedEvent() const override
    { return wxEVT_NOTEBOOK_PAGE_CHANGED; }

    virtual wxEventType GetChangingEvent() const override
    { return wxEVT_NOTEBOOK_PAGE_CHANGING; }

    std::unique_ptr<wxNotebook> m_notebook;

    int m_numPageChanges = 0;

    wxDECLARE_NO_COPY_CLASS(NotebookTestCase);
};

wxBOOK_CTRL_BASE_TESTS(NotebookTestCase, "Notebook",
                       "[notebook][book]");

// wxNotebook supports images, unlike most of the other book controls.
wxBOOK_CTRL_BASE_TEST_CASE(NotebookTestCase, "Notebook", Image,
                           "[notebook][book]");

NotebookTestCase::NotebookTestCase()
{
    m_notebook = make_unique<wxNotebook>(wxTheApp->GetTopWindow(), wxID_ANY,
                                         wxDefaultPosition, wxSize(400, 200));
    AddPanels();
}


TEST_CASE_METHOD(NotebookTestCase, "Notebook::RowCount", "[notebook]")
{
    CHECK(m_notebook->GetRowCount() == 1);

#ifdef __WXMSW__
    m_notebook = make_unique<wxNotebook>(wxTheApp->GetTopWindow(), wxID_ANY,
                                         wxDefaultPosition, wxSize(400, 200),
                                         wxNB_MULTILINE);

    for( unsigned int i = 0; i < 10; i++ )
    {
        m_notebook->AddPage(new wxPanel(m_notebook.get()), "Panel", false, 0);
    }

    CHECK( m_notebook->GetRowCount() != 1 );
#endif
}

TEST_CASE_METHOD(NotebookTestCase, "Notebook::NoEventsOnDestruction",
                 "[notebook]")
{
    // We can't use EventCounter helper here as it doesn't deal with the window
    // it's connected to being destroyed during its life-time, so do it
    // manually.
    m_notebook->Bind(wxEVT_NOTEBOOK_PAGE_CHANGED,
                     &NotebookTestCase::OnPageChanged, this);

    // Normally deleting a page before the selected one results in page
    // selection changing and the corresponding event.
    m_notebook->DeletePage(static_cast<size_t>(0));
    CHECK( m_numPageChanges == 1 );

    // But deleting the entire control shouldn't generate any events, yet it
    // used to do under GTK+ 3 when a page different from the first one was
    // selected.
    m_notebook->ChangeSelection(1);
    m_notebook.release()->Destroy();
    CHECK( m_numPageChanges == 1 );
}

TEST_CASE("wxNotebook::AddPageEvents", "[wxNotebook][AddPage][event]")
{
    wxNotebook* const
        notebook = new wxNotebook(wxTheApp->GetTopWindow(), wxID_ANY,
                                  wxDefaultPosition, wxSize(400, 200));
    std::unique_ptr<wxNotebook> cleanup(notebook);

    CHECK( notebook->GetSelection() == wxNOT_FOUND );

    EventCounter countPageChanging(notebook, wxEVT_NOTEBOOK_PAGE_CHANGING);
    EventCounter countPageChanged(notebook, wxEVT_NOTEBOOK_PAGE_CHANGED);

    // Add the first page, it is special.
    notebook->AddPage(new wxPanel(notebook), "Initial page");

    // The selection should have been changed.
    CHECK( notebook->GetSelection() == 0 );

    // But no events should have been generated.
    CHECK( countPageChanging.GetCount() == 0 );
    CHECK( countPageChanged.GetCount() == 0 );


    // Add another page without selecting it.
    notebook->AddPage(new wxPanel(notebook), "Unselected page");

    // Selection shouldn't have changed.
    CHECK( notebook->GetSelection() == 0 );

    // And no events should have been generated, of course.
    CHECK( countPageChanging.GetCount() == 0 );
    CHECK( countPageChanged.GetCount() == 0 );


    // Finally add another page and do select it.
    notebook->AddPage(new wxPanel(notebook), "Selected page", true);

    // It should have become selected.
    CHECK( notebook->GetSelection() == 2 );

    // And events for the selection change should have been generated.
    CHECK( countPageChanging.GetCount() == 1 );
    CHECK( countPageChanged.GetCount() == 1 );
}

#ifdef __WXMSW__

TEST_CASE("wxNotebook::NavigateToPageWithoutFocusableChildren",
          "[wxNotebook][focus]")
{
    std::unique_ptr<wxPanel> panel(new wxPanel(wxTheApp->GetTopWindow()));

    wxNotebook* const notebook = new wxNotebook(panel.get(), wxID_ANY);
    wxPanel* const page = new wxPanel(notebook);
    new wxStaticText(page, wxID_ANY, "Only a label");
    notebook->AddPage(page, "Page without focusable children");

    wxTextCtrl* const text = new wxTextCtrl(panel.get(), wxID_ANY);

    // TAB from the tab control should go to the next control after the
    // notebook, as there is nothing to focus in the page.
    notebook->SetFocus();

    wxNavigationKeyEvent eventForward;
    eventForward.SetDirection(true);
    eventForward.SetFromTab(true);
    eventForward.SetEventObject(notebook);
    CHECK( notebook->HandleWindowEvent(eventForward) );
    CHECK( wxWindow::FindFocus() == text );

    // And Shift-TAB from outside should stop at the tab control itself.
    wxNavigationKeyEvent eventBackward;
    eventBackward.SetDirection(false);
    eventBackward.SetFromTab(true);
    eventBackward.SetEventObject(panel.get());
    CHECK( notebook->HandleWindowEvent(eventBackward) );
    CHECK( wxWindow::FindFocus() == notebook );
}

#endif // __WXMSW__

TEST_CASE_METHOD(NotebookTestCase, "Notebook::GetTabRect", "[notebook]")
{
    wxNotebook *notebook = new wxNotebook(wxTheApp->GetTopWindow(), wxID_ANY,
                                          wxDefaultPosition, wxSize(400, 200));
    std::unique_ptr<wxNotebook> cleanup(notebook);

    notebook->AddPage(new wxPanel(notebook), "Page");

    // This function is only really implemented for wxMSW and wxUniv currently.
#if defined(__WXMSW__) || defined(__WXUNIVERSAL__)
    // Create many pages, so that at least some of the are not visible.
    for ( size_t i = 0; i < 30; i++ )
        notebook->AddPage(new wxPanel(notebook), "Page");

    const wxRect rectPage = notebook->GetTabRect(0);
    REQUIRE(rectPage.width != 0);
    REQUIRE(rectPage.height != 0);

    int x = rectPage.x + rectPage.width;
    for ( size_t i = 1; i < notebook->GetPageCount(); i++ )
    {
        wxRect r = notebook->GetTabRect(i);

        if (wxIsRunningUnderWine())
        {
            // Wine behaves different than Windows. Windows reports the size of a
            // tab even if it is not visible while Wine returns an empty rectangle.
            if ( r == wxRect() )
            {
                WARN("Skipping test for pages after " << i << " under Wine.");
                break;
            }
        }

        INFO("Page #" << i << ": rect=" << r);
        REQUIRE(r.x == x);
        REQUIRE(r.y == rectPage.y);
        REQUIRE(r.width == rectPage.width);
        REQUIRE(r.height == rectPage.height);

        x += r.width;
    }
#else // !(__WXMSW__ || __WXUNIVERSAL__)
    WX_ASSERT_FAILS_WITH_ASSERT( notebook->GetTabRect(0) );
#endif // ports
}

TEST_CASE_METHOD(NotebookTestCase, "Notebook::HitTestFlags", "[notebook]")
{
    std::unique_ptr<wxNotebook> notebook;

#if defined(__WXMSW__) || defined(__WXUNIVERSAL__)
    long style = 0;

    SECTION("Top") { style = wxBK_TOP; }
    SECTION("Bottom") { style = wxBK_BOTTOM; }
    SECTION("Left") { style = wxBK_LEFT; }
    SECTION("Right") { style = wxBK_RIGHT; }

    INFO("Style=" << style);

    const bool isVertical = style == wxBK_TOP || style == wxBK_BOTTOM;

    // HitTest() uses TCM_HITTEST for the vertical orientations and it doesn't
    // seem to work correctly under Wine, so skip the test there (for the
    // horizontal tabs we use our own code which does work even under Wine).
    if ( isVertical && wxIsRunningUnderWine() )
        return;

    notebook = make_unique<wxNotebook>(wxTheApp->GetTopWindow(), wxID_ANY,
                                       wxPoint(0, 0), wxSize(400, 200),
                                       style);

    // Simulate an icon of standard size, its contents doesn't matter.
    const wxSize imageSize(16, 16);
    wxBookCtrlBase::Images images;
    images.push_back(wxBitmapBundle::FromBitmap(wxBitmap(imageSize)));
    notebook->SetImages(images);

    notebook->AddPage(new wxPanel(notebook.get()), "First Page", false, 0);

    const wxRect r = notebook->GetTabRect(0);
    INFO("Rect=" << r);

    wxPoint pt;
    if ( isVertical )
        pt.y = r.y + r.height / 2;
    else
        pt.x = r.x + r.width / 2;

    int nowhere = 0;
    int onIcon = 0;
    int onLabel = 0;
    int onItem = 0;

    const int d = isVertical ? r.width : r.height;
    for (int i = 0; i < d; i++)
    {
        long flags = 0;
        notebook->HitTest(pt, &flags);

        if (flags & wxBK_HITTEST_NOWHERE)
            nowhere++;

        if (flags & wxBK_HITTEST_ONICON)
            onIcon++;

        if (flags & wxBK_HITTEST_ONLABEL)
            onLabel++;

        if (flags & wxBK_HITTEST_ONITEM)
            onItem++;

        if (isVertical)
            pt.x++;
        else
            pt.y++;
    }

    CHECK(nowhere);
    CHECK(onIcon);
    CHECK(onLabel);
    CHECK(onItem);
#else // !(__WXMSW__ || __WXUNIVERSAL__)
    notebook = make_unique<wxNotebook>(wxTheApp->GetTopWindow(), wxID_ANY,
                                       wxDefaultPosition, wxSize(400, 200));
    notebook->AddPage(new wxPanel(notebook.get()), "First Page");

    WX_ASSERT_FAILS_WITH_ASSERT(notebook->GetTabRect(0));
#endif // ports
}

#ifdef __WXGTK4__

#include "wx/gtk/private/wrapgtk.h"
#include "waitfor.h"

// Under GTK 4 a vetoed page change is undone from an idle callback, and the
// handler that vetoed it may destroy the notebook before that runs. The page
// is switched through GTK, as a click on a tab does.
TEST_CASE("wxNotebook::DestroyedAfterVeto", "[notebook][gtk]")
{
    const auto makeVetoingNotebook = []()
    {
        wxNotebook* const nb =
            new wxNotebook(wxTheApp->GetTopWindow(), wxID_ANY);
        nb->AddPage(new wxPanel(nb), "First");
        nb->AddPage(new wxPanel(nb), "Second");
        nb->Bind(wxEVT_NOTEBOOK_PAGE_CHANGING,
                 [](wxBookCtrlEvent& event) { event.Veto(); });
        return nb;
    };

    // The control: left alone, the idle callback really does put the first
    // page back, so the case below has one queued when it deletes.
    {
        std::unique_ptr<wxNotebook> nb(makeVetoingNotebook());
        GtkNotebook* const widget = GTK_NOTEBOOK(nb->GetHandle());

        gtk_notebook_set_current_page(widget, 1);
        CHECK( gtk_notebook_get_current_page(widget) == 1 );

        CHECK( WaitFor("vetoed page change undone", [widget]()
               { return gtk_notebook_get_current_page(widget) == 0; }) );
    }

    // Destroyed before the idle callback runs. Only valgrind or an address
    // sanitizer sees the freed notebook being read.
    {
        wxNotebook* const nb = makeVetoingNotebook();
        gtk_notebook_set_current_page(GTK_NOTEBOOK(nb->GetHandle()), 1);
        delete nb;

        YieldForAWhile();
    }
}

TEST_CASE("wxNotebook::HitTestTabs", "[notebook][gtk]")
{
    long style = 0;
    SECTION("Top") { style = wxBK_TOP; }
    SECTION("Bottom") { style = wxBK_BOTTOM; }
    SECTION("Left") { style = wxBK_LEFT; }
    SECTION("Right") { style = wxBK_RIGHT; }

    auto nb = make_unique<wxNotebook>(wxTheApp->GetTopWindow(), wxID_ANY,
                                      wxDefaultPosition, wxSize(400, 300),
                                      style);
    for ( const char* text : { "First", "Second one", "Third" } )
        nb->AddPage(new wxPanel(nb.get()), text);

    GtkNotebook* const widget = GTK_NOTEBOOK(nb->GetHandle());

    for ( int n = 0; n < int(nb->GetPageCount()); ++n )
    {
        GtkWidget* const label = gtk_notebook_get_tab_label(
            widget, gtk_notebook_get_nth_page(widget, n));

        // GTK knows where the tab really is.
        graphene_rect_t bounds = GRAPHENE_RECT_INIT(0, 0, 0, 0);
        REQUIRE( WaitFor("tab layout", [&]()
            {
                return gtk_widget_compute_bounds(label, GTK_WIDGET(widget),
                                                 &bounds) &&
                        bounds.size.width > 0;
            }) );

        const wxPoint pt(int(bounds.origin.x + bounds.size.width / 2),
                         int(bounds.origin.y + bounds.size.height / 2));

        INFO("Tab " << n << " at (" << pt.x << "," << pt.y << ")");

        long flags = 0;
        CHECK( nb->HitTest(pt, &flags) == n );
        CHECK( (flags & wxBK_HITTEST_ONLABEL) != 0 );
    }

    // Both far corners of the page, which lie on the page whatever side the
    // tabs are on, and whatever size the theme gives them.
    graphene_rect_t page = GRAPHENE_RECT_INIT(0, 0, 0, 0);
    REQUIRE( gtk_widget_compute_bounds(nb->GetCurrentPage()->GetHandle(),
                                       GTK_WIDGET(widget), &page) );
    const int left = int(page.origin.x) + 2;
    const int top = int(page.origin.y) + 2;
    const int right = int(page.origin.x + page.size.width) - 3;
    const int bottom = int(page.origin.y + page.size.height) - 3;
    for ( const wxPoint& pt : { wxPoint(left, top), wxPoint(right, bottom) } )
    {
        INFO("Page point (" << pt.x << "," << pt.y << ")");

        long flags = 0;
        CHECK( nb->HitTest(pt, &flags) == wxNOT_FOUND );
        CHECK( (flags & wxBK_HITTEST_ONPAGE) != 0 );
    }

    // And a point which is on neither a tab nor the page: the notebook's
    // corner on the tabs' side, past the last tab.
    const int nbWidth = nb->GetSize().x;
    const int nbHeight = nb->GetSize().y;
    wxPoint outside;
    switch ( style )
    {
        case wxBK_TOP:    outside = wxPoint(nbWidth - 3, 2); break;
        case wxBK_BOTTOM: outside = wxPoint(nbWidth - 3, nbHeight - 3); break;
        case wxBK_LEFT:   outside = wxPoint(2, nbHeight - 3); break;
        case wxBK_RIGHT:  outside = wxPoint(nbWidth - 3, nbHeight - 3); break;
    }

    INFO("Outside point (" << outside.x << "," << outside.y << ")");
    long flags = 0;
    CHECK( nb->HitTest(outside, &flags) == wxNOT_FOUND );
    CHECK( flags == wxBK_HITTEST_NOWHERE );
}

#endif // __WXGTK4__

#endif //wxUSE_NOTEBOOK

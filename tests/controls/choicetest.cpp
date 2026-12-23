///////////////////////////////////////////////////////////////////////////////
// Name:        tests/controls/choice.cpp
// Purpose:     wxChoice unit test
// Author:      Steven Lamerton
// Created:     2010-06-29
// Copyright:   (c) 2010 Steven Lamerton
///////////////////////////////////////////////////////////////////////////////

#include "testprec.h"

#if wxUSE_CHOICE


#ifndef WX_PRECOMP
    #include "wx/app.h"
    #include "wx/choice.h"
#endif // WX_PRECOMP

#include "itemcontainertest.h"
#include "testableframe.h"
#include "waitfor.h"

#include "wx/uiaction.h"

#ifdef __WXGTK4__
    #include "wx/gtk/private/wrapgtk.h"
#endif // __WXGTK4__

#include <memory>

class ChoiceTestCase : public ItemContainerTestCase
{
public:
    ChoiceTestCase();

protected:
    virtual wxItemContainer *GetContainer() const override
    { return m_choice.get(); }
    virtual wxWindow *GetContainerWindow() const override
    { return m_choice.get(); }

    std::unique_ptr<wxChoice> m_choice;

    wxDECLARE_NO_COPY_CLASS(ChoiceTestCase);
};

wxITEM_CONTAINER_TESTS(ChoiceTestCase, "Choice",
                       "[choice][item-container]");

ChoiceTestCase::ChoiceTestCase()
{
    m_choice = make_unique<wxChoice>(wxTheApp->GetTopWindow(), wxID_ANY);
}


TEST_CASE_METHOD(ChoiceTestCase, "Choice::Sort", "[choice]")
{
#if !defined(__WXOSX__)
    m_choice = make_unique<wxChoice>(wxTheApp->GetTopWindow(), wxID_ANY,
                                     wxDefaultPosition, wxDefaultSize, 0,
                                     nullptr, wxCB_SORT);

    wxArrayString testitems;
    testitems.Add("aaa");
    testitems.Add("Aaa");
    testitems.Add("aba");
    testitems.Add("aaab");
    testitems.Add("aab");
    testitems.Add("AAA");

    m_choice->Append(testitems);

    CHECK(m_choice->GetString(0) == "AAA");
    CHECK(m_choice->GetString(1) == "Aaa");
    CHECK(m_choice->GetString(2) == "aaa");
    CHECK(m_choice->GetString(3) == "aaab");
    CHECK(m_choice->GetString(4) == "aab");
    CHECK(m_choice->GetString(5) == "aba");

    m_choice->Append("a");

    CHECK(m_choice->GetString(0) == "a");
#endif
}

TEST_CASE_METHOD(ChoiceTestCase, "Choice::GetBestSize", "[choice]")
{
    wxArrayString testitems;
    testitems.Add("1");
    testitems.Add("11");
    m_choice->Append(testitems);

    SECTION("Normal best size")
    {
        // nothing to do here
    }

    // Ensure that the hidden control return a valid best size too.
    SECTION("Hidden best size")
    {
        m_choice->Hide();
    }

    wxYield();

    m_choice->InvalidateBestSize();
    const wxSize bestSize = m_choice->GetBestSize();

    CHECK(bestSize.GetWidth() > m_choice->FromDIP(30));
    CHECK(bestSize.GetWidth() < m_choice->FromDIP(120));
    CHECK(bestSize.GetHeight() > m_choice->FromDIP(15));
    CHECK(bestSize.GetHeight() < m_choice->FromDIP(35));
}

#ifdef __WXGTK4__

TEST_CASE_METHOD(ChoiceTestCase, "Choice::ChangeSelectedString",
                 "[choice][gtk]")
{
    m_choice->Append("first");
    m_choice->Append("second");
    m_choice->SetSelection(1);

    const auto shown = [this]()
    {
        GtkWidget* const label =
            gtk_menu_button_get_child(GTK_MENU_BUTTON(m_choice->GetHandle()));
        return wxString::FromUTF8(gtk_label_get_label(GTK_LABEL(label)));
    };

    CHECK( shown() == "second" );

    m_choice->SetString(1, "changed");
    CHECK( m_choice->GetStringSelection() == "changed" );
    CHECK( shown() == "changed" );
}

#if wxUSE_UIACTIONSIMULATOR

TEST_CASE_METHOD(ChoiceTestCase, "Choice::CancelPopup", "[choice][gtk]")
{
    if ( !EnableUITests() )
        return;

    for ( int n = 0; n < 100; ++n )
        m_choice->Append(wxString::Format("item %d", n));
    m_choice->SetSelection(80);
    m_choice->SetSize(m_choice->GetBestSize());

    EventCounter selected(m_choice.get(), wxEVT_CHOICE);

    GtkWidget* const popover = GTK_WIDGET(
        gtk_menu_button_get_popover(GTK_MENU_BUTTON(m_choice->GetHandle())));
    const auto isShown = [popover]()
    {
        return gtk_widget_get_mapped(popover) != 0;
    };

    YieldForAWhile();

    wxUIActionSimulator sim;
    const wxSize size = m_choice->GetSize();
    sim.MouseMove(m_choice->ClientToScreen(wxPoint(size.x / 2, size.y / 2)));
    wxYield();
    sim.MouseClick();
    REQUIRE( WaitFor("popup", isShown, 1000) );

    // The current item must be visible when it opens.
    GtkAdjustment* const adj = gtk_scrolled_window_get_vadjustment(
        GTK_SCROLLED_WINDOW(gtk_popover_get_child(GTK_POPOVER(popover))));
    CHECK( WaitFor("scroll", [adj]()
        { return gtk_adjustment_get_value(adj) > 0; }) );

    // Moving through the list is not choosing from it...
    sim.Char(WXK_UP);
    YieldForAWhile();
    sim.Char(WXK_UP);
    YieldForAWhile();
    CHECK( m_choice->GetSelection() == 80 );

    // ... and neither is closing it.
    sim.Char(WXK_ESCAPE);
    REQUIRE( WaitFor("popup closed", [&]() { return !isShown(); }, 1000) );
    CHECK( m_choice->GetSelection() == 80 );
    CHECK( selected.GetCount() == 0 );

    // The control: activating an item does choose it.
    sim.MouseClick();
    REQUIRE( WaitFor("popup again", isShown, 1000) );
    sim.Char(WXK_UP);
    YieldForAWhile();
    sim.Char(WXK_RETURN);
    CHECK( WaitFor("selection", [&]() { return selected.GetCount() == 1; }) );
    CHECK( m_choice->GetSelection() == 79 );
}

#endif // wxUSE_UIACTIONSIMULATOR

#endif // __WXGTK4__

#endif //wxUSE_CHOICE

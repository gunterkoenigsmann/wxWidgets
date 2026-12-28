///////////////////////////////////////////////////////////////////////////////
// Name:        tests/menu/menu.cpp
// Purpose:     wxMenu unit test
// Author:      wxWidgets team
// Created:     2010-11-10
// Copyright:   (c) 2010 wxWidgets team
///////////////////////////////////////////////////////////////////////////////

// ----------------------------------------------------------------------------
// headers
// ----------------------------------------------------------------------------

#include "testprec.h"

#if wxUSE_MENUBAR


#ifndef WX_PRECOMP
    #include "wx/wx.h"
#endif // WX_PRECOMP

#include "wx/combobox.h"
#include "wx/menu.h"
#include "wx/spinctrl.h"
#include "wx/srchctrl.h"
#include "wx/translation.h"
#include "wx/uiaction.h"

#include "testableframe.h"
#include "waitfor.h"

#ifdef __WXGTK4__
    #include "wx/gtk/private/wrapgtk.h"
#endif

#include <stdarg.h>

#include <memory>

// ----------------------------------------------------------------------------
// helper
// ----------------------------------------------------------------------------

namespace
{

enum
{
    MenuTestCase_Foo = 10000,
    MenuTestCase_SelectAll,
    MenuTestCase_Delete,
    MenuTestCase_Bar,
    MenuTestCase_ExtraAccel,
    MenuTestCase_ExtraAccels,
    MenuTestCase_SubmenuAccel,
    MenuTestCase_First
};

void PopulateMenu(wxMenu* menu, const wxString& name,  size_t& itemcount)
{
    // Start at item 1 to make it human-readable ;)
    for (int n=1; n<6; ++n, ++itemcount)
    {
        wxString label = name; label << n;
        menu->Append(MenuTestCase_First + itemcount, label, label + " help string");
    }
}

void RecursivelyCountMenuItems(const wxMenu* menu, size_t& count)
{
    CHECK( menu );

    count += menu->GetMenuItemCount();
    for (size_t n=0; n < menu->GetMenuItemCount(); ++n)
    {
        wxMenuItem* item = menu->FindItemByPosition(n);
        if (item->IsSubMenu())
        {
            RecursivelyCountMenuItems(item->GetSubMenu(), count);
        }
    }
}

} // anon namespace


// ----------------------------------------------------------------------------
// test class
// ----------------------------------------------------------------------------

class MenuTestCase
{
public:
    MenuTestCase() { CreateFrame(); }
    ~MenuTestCase() { m_frame->Destroy(); }

protected:
    void CreateFrame();


    wxFrame* m_frame;

    // Holds the number of menuitems contained in all the menus
    size_t m_itemCount;

    // Store here the id of a known submenu item, to be searched for later
    int m_submenuItemId;

    // and a sub-submenu item
    int m_subsubmenuItemId;

    wxArrayString m_menuLabels;

    // The menu containing the item with MenuTestCase_Bar id.
    wxMenu* m_menuWithBar;

    wxDECLARE_NO_COPY_CLASS(MenuTestCase);
};

void MenuTestCase::CreateFrame()
{
    m_frame = new wxFrame(wxTheApp->GetTopWindow(), wxID_ANY, "test frame");

    wxMenu *fileMenu = new wxMenu;
    wxMenu *helpMenu = new wxMenu;
    wxMenu *subMenu = new wxMenu;
    wxMenu *subsubMenu = new wxMenu;

    m_itemCount = 0;

    PopulateMenu(subsubMenu, "Subsubmenu item ", m_itemCount);

    // Store one of its IDs for later
    m_subsubmenuItemId = MenuTestCase_First + m_itemCount - 2;

    PopulateMenu(subMenu, "Submenu item ", m_itemCount);

    // Store one of its IDs for later
    m_submenuItemId = MenuTestCase_First + m_itemCount - 2;

    subMenu->AppendSubMenu(subsubMenu, "Subsubmen&u", "Test a subsubmenu");
    m_itemCount++;

    // Check GetTitle() returns the correct string _before_ appending to the bar
    fileMenu->SetTitle("&Foo\tCtrl-F");
    CHECK( fileMenu->GetTitle() == "&Foo\tCtrl-F" );

    PopulateMenu(fileMenu, "Filemenu item ", m_itemCount);

    fileMenu->Append(MenuTestCase_Foo, "&Foo\tCtrl-F", "Test item to be found");
    m_itemCount++;
    fileMenu->Append(MenuTestCase_SelectAll, "Select &all\tCtrl-A",
                     "Accelerator conflicting with wxTextCtrl");
    m_itemCount++;
    fileMenu->Append(MenuTestCase_Delete, "&Delete\tDEL",
                     "Another accelerator conflicting with wxTextCtrl");
    m_itemCount++;

    // Test adding an extra accelerator to the item before adding it to the menu.
    wxAcceleratorEntry entry;

    wxMenuItem* const
        extraAccel = new wxMenuItem(fileMenu, MenuTestCase_ExtraAccel, "Extra accels");

    CHECK( entry.FromString("Ctrl-U") );
    extraAccel->SetAccel(&entry);

    CHECK( entry.FromString("Ctrl-V") );
    extraAccel->AddExtraAccel(entry);

    fileMenu->Append(extraAccel);
    m_itemCount++;

    // And now also test adding 2 of them after creating the initial menu item.
    wxMenuItem* const
        extraAccels = fileMenu->Append(MenuTestCase_ExtraAccels, "Extra accels 2");
    m_itemCount++;

    CHECK( entry.FromString("Ctrl-T") );
    extraAccels->AddExtraAccel(entry);

    CHECK(entry.FromString("Shift-Ctrl-W"));
    extraAccels->AddExtraAccel(entry);

    CHECK(entry.FromString("Ctrl-W"));
    extraAccels->SetAccel(&entry);

    PopulateMenu(helpMenu, "Helpmenu item ", m_itemCount);
    helpMenu->Append(MenuTestCase_Bar, "Bar\tF1");
    m_itemCount++;
    m_menuWithBar = helpMenu;
    helpMenu->AppendSubMenu(subMenu, "Sub&menu", "Test a submenu");
    m_itemCount++;

    // Use an arraystring here, to help with future tests
    m_menuLabels.Add("&File");
    m_menuLabels.Add("&Help");

    wxMenuBar *menuBar = new wxMenuBar();
    menuBar->Append(fileMenu, m_menuLabels[0]);
    menuBar->Append(helpMenu, m_menuLabels[1]);
    m_frame->SetMenuBar(menuBar);
}

TEST_CASE_METHOD(MenuTestCase, "Menu::FindInMenubar", "[menu]")
{
    wxMenuBar* bar = m_frame->GetMenuBar();

    // Find by name:
    CHECK( bar->FindMenu("File") != wxNOT_FOUND );
    CHECK( bar->FindMenu("&File") != wxNOT_FOUND );
    CHECK( bar->FindMenu("&Fail") == wxNOT_FOUND );

    // Find by menu name plus item name:
    CHECK( bar->FindMenuItem("File", "Foo") != wxNOT_FOUND );
    CHECK( bar->FindMenuItem("&File", "&Foo") != wxNOT_FOUND );
    // and using the menu label
    int index = bar->FindMenu("&File");
    CHECK( index != wxNOT_FOUND );
    wxString menulabel = bar->GetMenuLabel(index);
    CHECK( bar->FindMenuItem(menulabel, "&Foo") != wxNOT_FOUND );
    // and title
    wxString menutitle = bar->GetMenu(index)->GetTitle();
    CHECK( bar->FindMenuItem(menutitle, "&Foo") != wxNOT_FOUND );

    // Find by position:
    for (size_t n=0; n < bar->GetMenuCount(); ++n)
    {
        CHECK( bar->GetMenu(n) );
    }

    // Find by id:
    wxMenu* menu = nullptr;
    wxMenuItem* item = nullptr;
    item = bar->FindItem(MenuTestCase_Foo, &menu);
    CHECK( item );
    CHECK( menu );
    // Check that the correct menu was found
    CHECK( menu->FindChildItem(MenuTestCase_Foo) );

    // Find submenu item:
    item = bar->FindItem(m_submenuItemId, &menu);
    CHECK( item );
    CHECK( menu );
    // and, for completeness, a subsubmenu one:
    item = bar->FindItem(m_subsubmenuItemId, &menu);
    CHECK( item );
    CHECK( menu );
}

#ifdef __WXGTK__

// Only wxGTK also looks for the menu title among the submenus.
TEST_CASE_METHOD(MenuTestCase, "Menu::FindInSecondSubMenu", "[menu]")
{
    wxMenu* const menu = new wxMenu;
    wxMenu* const sub1 = new wxMenu("One");
    wxMenu* const sub2 = new wxMenu("Two");
    sub1->Append(MenuTestCase_First, "In one");
    sub2->Append(MenuTestCase_First + 1, "In two");
    menu->AppendSubMenu(sub1, "One");
    menu->AppendSubMenu(sub2, "Two");

    wxMenuBar* const bar = m_frame->GetMenuBar();
    bar->Append(menu, "Outer");

    CHECK( bar->FindMenuItem("One", "In one") == MenuTestCase_First );
    CHECK( bar->FindMenuItem("Two", "In two") == MenuTestCase_First + 1 );
}

#endif // __WXGTK__

TEST_CASE_METHOD(MenuTestCase, "Menu::FindInMenu", "[menu]")
{
    wxMenuBar* bar = m_frame->GetMenuBar();

    // Find by name:
    wxMenu* menuFind = bar->GetMenu(0);
    CHECK( menuFind->FindItem("Foo") != wxNOT_FOUND );
    CHECK( menuFind->FindItem("&Foo") != wxNOT_FOUND );
    // and for submenus
    wxMenu* menuHelp = bar->GetMenu(1);
    CHECK( menuHelp->FindItem("Submenu") != wxNOT_FOUND );
    CHECK( menuHelp->FindItem("Sub&menu") != wxNOT_FOUND );

    // Find by position:
    size_t n;
    for (n=0; n < menuHelp->GetMenuItemCount(); ++n)
    {
        CHECK( menuHelp->FindItemByPosition(n) );
    }

    // Find by id:
    CHECK( menuHelp->FindItem(MenuTestCase_Bar) );
    CHECK( !menuHelp->FindItem(MenuTestCase_Foo) );

    for (n=0; n < menuHelp->GetMenuItemCount(); ++n)
    {
        size_t locatedAt;
        wxMenuItem* itemByPos = menuHelp->FindItemByPosition(n);
        CHECK( itemByPos );
        wxMenuItem* itemById = menuHelp->FindChildItem(itemByPos->GetId(), &locatedAt);
        CHECK( itemById == itemByPos );
        CHECK( n == locatedAt );
    }

    // Find submenu item:
    for (n=0; n < menuHelp->GetMenuItemCount(); ++n)
    {
        wxMenuItem* item = menuHelp->FindItemByPosition(n);
        if (item->IsSubMenu())
        {
            wxMenu* submenu;
            wxMenuItem* submenuItem = menuHelp->FindItem(m_submenuItemId, &submenu);
            CHECK( submenuItem );
            CHECK( item->GetSubMenu() == submenu );
        }
    }
}

#if wxUSE_ACCEL

TEST_CASE_METHOD(MenuTestCase, "Menu::FindItemForAccelKey", "[menu][accelentry]")
{
    wxMenuBar* const bar = m_frame->GetMenuBar();

    wxKeyEvent event(wxEVT_KEY_DOWN);
    event.m_keyCode = 'F';
    event.SetControlDown(true);

    wxMenuItem* item = bar->FindItemForAccelKey(event);
    REQUIRE( item );
    CHECK( item->GetId() == MenuTestCase_Foo );

    // Items of the other menus are found too.
    event.m_keyCode = WXK_F1;
    event.SetControlDown(false);
    item = bar->FindItemForAccelKey(event);
    REQUIRE( item );
    CHECK( item->GetId() == MenuTestCase_Bar );

    // Extra accelerators are taken into account as well.
    event.m_keyCode = 'V';
    event.SetControlDown(true);
    item = bar->FindItemForAccelKey(event);
    REQUIRE( item );
    CHECK( item->GetId() == MenuTestCase_ExtraAccel );

    // And so are the items of the submenus.
    wxMenu* submenu = nullptr;
    REQUIRE( bar->FindItem(m_submenuItemId, &submenu) );
    REQUIRE( submenu );
    submenu->Append(MenuTestCase_SubmenuAccel, "Submenu accel\tCtrl-J");

    event.m_keyCode = 'J';
    item = bar->FindItemForAccelKey(event);
    REQUIRE( item );
    CHECK( item->GetId() == MenuTestCase_SubmenuAccel );

    // Keys not used by any accelerator are not found.
    event.m_keyCode = 'Z';
    CHECK( !bar->FindItemForAccelKey(event) );

    // Neither are the keys used by them with different modifiers.
    event.m_keyCode = 'F';
    event.SetShiftDown(true);
    CHECK( !bar->FindItemForAccelKey(event) );
}

#endif // wxUSE_ACCEL

TEST_CASE_METHOD(MenuTestCase, "Menu::EnableTop", "[menu]")
{
    wxMenuBar* const bar = m_frame->GetMenuBar();
    CHECK( bar->IsEnabledTop(0) );
    bar->EnableTop( 0, false );
    CHECK( !bar->IsEnabledTop(0) );
    bar->EnableTop( 0, true );
    CHECK( bar->IsEnabledTop(0) );
}

#ifdef __WXGTK__
// The menus of a menu bar, submenus included, are laid out in its direction.
TEST_CASE_METHOD(MenuTestCase, "Menu::LayoutDirection", "[menu][rtl]")
{
    wxMenuBar* const bar = m_frame->GetMenuBar();
    wxMenu* const menu = bar->GetMenu(0);

    wxMenuItem* const subItem = bar->FindItem(m_submenuItemId);
    REQUIRE( subItem );
    wxMenu* const submenu = subItem->GetMenu();
    REQUIRE( submenu != menu );

    for ( wxLayoutDirection dir : { wxLayout_RightToLeft,
                                    wxLayout_LeftToRight } )
    {
        INFO("direction " << dir);

        bar->SetLayoutDirection(dir);
        CHECK( bar->GetLayoutDirection() == dir );
        CHECK( menu->GetLayoutDirection() == dir );
        CHECK( submenu->GetLayoutDirection() == dir );
    }
}
#endif // __WXGTK__

TEST_CASE_METHOD(MenuTestCase, "Menu::Count", "[menu]")
{
    wxMenuBar* bar = m_frame->GetMenuBar();
    // I suppose you could call this "counting menubars" :)
    CHECK( bar );

    CHECK( 2 == bar->GetMenuCount() );

    size_t count = 0;
    for (size_t n=0; n < bar->GetMenuCount(); ++n)
    {
        RecursivelyCountMenuItems(bar->GetMenu(n), count);
    }
    CHECK( m_itemCount == count );
}

TEST_CASE_METHOD(MenuTestCase, "Menu::Labels", "[menu]")
{
    wxMenuBar* bar = m_frame->GetMenuBar();
    CHECK( bar );
    wxMenu* filemenu;
    wxMenuItem* itemFoo = bar->FindItem(MenuTestCase_Foo, &filemenu);
    CHECK( itemFoo );
    CHECK( filemenu );

    // These return labels including mnemonics/accelerators:

    // wxMenuBar
    CHECK( bar->GetMenuLabel(0) == "&File" );
    CHECK( bar->GetLabel(MenuTestCase_Foo) == "&Foo\tCtrl-F" );

    // wxMenu
    CHECK( filemenu->GetTitle() == "&File" );
    CHECK( filemenu->GetLabel(MenuTestCase_Foo) == "&Foo\tCtrl-F" );

    // wxMenuItem
    CHECK( itemFoo->GetItemLabel() == "&Foo\tCtrl-F" );

    // These return labels stripped of mnemonics/accelerators:

    // wxMenuBar
    CHECK( bar->GetMenuLabelText(0) == "File" );

    // wxMenu
    CHECK( filemenu->GetLabelText(MenuTestCase_Foo) == "Foo" );

    // wxMenuItem
    CHECK( itemFoo->GetItemLabelText() == "Foo" );
    CHECK( wxMenuItem::GetLabelText("&Foo\tCtrl-F") == "Foo" );
}

#ifdef __WXGTK4__

namespace
{

// The popover the menu bar opens for its menu at the given position.
GtkWidget* GetMenuBarPopover(wxMenuBar* bar, size_t pos)
{
    GtkWidget* item = gtk_widget_get_first_child(bar->GetHandle());
    for ( size_t n = 0; item && n < pos; ++n )
        item = gtk_widget_get_next_sibling(item);

    for ( GtkWidget* child = item ? gtk_widget_get_first_child(item) : nullptr;
          child;
          child = gtk_widget_get_next_sibling(child) )
    {
        if ( GTK_IS_POPOVER(child) )
            return child;
    }

    return nullptr;
}

} // anonymous namespace

// Menus are updated when they are opened, as under GTK+ 3, and not on every
// idle event: walking every item of every menu each time is what kept an idle
// wxMaxima, whose menus have hundreds of items, at several percent of a core.
TEST_CASE_METHOD(MenuTestCase, "Menu::UpdateUIOnOpen", "[menu]")
{
    int updates = 0;
    m_frame->Bind(wxEVT_UPDATE_UI, [&](wxUpdateUIEvent& event)
    {
        ++updates;
        event.Enable(false);
    }, MenuTestCase_Bar);

    int opened = 0;
    m_frame->Bind(wxEVT_MENU_OPEN, [&](wxMenuEvent& event)
    {
        if ( event.GetMenu() == m_menuWithBar )
            ++opened;
        event.Skip();
    });

    m_frame->UpdateWindowUI(wxUPDATE_UI_FROMIDLE);
    CHECK( updates == 0 );
    CHECK( m_menuWithBar->IsEnabled(MenuTestCase_Bar) );

    wxMenuBar* const bar = m_frame->GetMenuBar();
    GtkWidget* const popover =
        GetMenuBarPopover(bar, bar->FindMenu(m_menuLabels[1]));
    REQUIRE( popover );

    gtk_widget_set_visible(popover, TRUE);
    gtk_widget_set_visible(popover, FALSE);

    CHECK( opened == 1 );
    CHECK( updates > 0 );
    CHECK( !m_menuWithBar->IsEnabled(MenuTestCase_Bar) );
}

// An accelerator activates an item without its menu being opened, so the item
// has to be brought up to date first, or it acts on whatever state the menu
// was last opened with.
TEST_CASE_METHOD(MenuTestCase, "Menu::UpdateUIOnAccel", "[menu]")
{
    bool enable = false;
    m_frame->Bind(wxEVT_UPDATE_UI, [&](wxUpdateUIEvent& event)
    {
        event.Enable(enable);
    }, MenuTestCase_Bar);

    int activated = 0;
    m_frame->Bind(wxEVT_MENU, [&](wxCommandEvent&) { ++activated; },
                  MenuTestCase_Bar);

    wxMenuItem* const item = m_frame->GetMenuBar()->FindItem(MenuTestCase_Bar);
    REQUIRE( item );

    CHECK( !item->GTKActivate() );
    CHECK( activated == 0 );

    // The control: the same activation goes through once the handler allows
    // it, so the refusal above was the update and not a broken activation.
    enable = true;
    CHECK( item->GTKActivate() );
    CHECK( activated == 1 );
}

#endif // __WXGTK4__

#if wxUSE_INTL

static wxString
GetTranslatedString(const wxTranslations& trans, const wxString& s)
{
    const wxString* t = trans.GetTranslatedString(s);
    return t ? *t : s;
}

TEST_CASE_METHOD(MenuTestCase, "Menu::TranslatedMnemonics", "[menu]")
{
    // Check that appended mnemonics are correctly stripped;
    // see https://github.com/wxWidgets/wxWidgets/issues/16736
    wxTranslations trans;
    trans.SetLanguage(wxLANGUAGE_JAPANESE);
    wxFileTranslationsLoader::AddCatalogLookupPathPrefix("./intl");
    CHECK( trans.AddCatalog("internat") );

    // Check the translation is being used:
    CHECK( wxString("&File") != GetTranslatedString(trans, "&File") );

    wxString filemenu = m_frame->GetMenuBar()->GetMenuLabel(0);
    CHECK(wxStripMenuCodes(GetTranslatedString(trans, filemenu), wxStrip_Menu) == wxStripMenuCodes(GetTranslatedString(trans, "&File"), wxStrip_Menu) );

    // Test strings that have shortcuts. Duplicate non-mnemonic translations
    // exist for both "Edit" and "View", for ease of comparison
    CHECK(wxStripMenuCodes(GetTranslatedString(trans, "E&dit\tCtrl+E"), wxStrip_Menu) == GetTranslatedString(trans, "Edit") );

    // "Vie&w" also has a space before the (&W)
    CHECK(wxStripMenuCodes(GetTranslatedString(trans, "Vie&w\tCtrl+V"), wxStrip_Menu) == GetTranslatedString(trans, "View") );

    // Test a 'normal' mnemonic too: the translation is "Preten&d"
    CHECK(wxStripMenuCodes(GetTranslatedString(trans, "B&ogus"), wxStrip_Menu) == "Pretend" );
}
#endif // wxUSE_INTL

TEST_CASE_METHOD(MenuTestCase, "Menu::RadioItems", "[menu]")
{
    wxMenuBar * const bar = m_frame->GetMenuBar();
    wxMenu * const menu = new wxMenu;
    bar->Append(menu, "&Radio");

    // Adding consecutive radio items creates a radio group.
    menu->AppendRadioItem(MenuTestCase_First, "Radio 0");
    menu->AppendRadioItem(MenuTestCase_First + 1, "Radio 1");

    // First item of a radio group is checked by default.
    CHECK( menu->IsChecked(MenuTestCase_First) );

    // Subsequent items in a group are not checked.
    CHECK( !menu->IsChecked(MenuTestCase_First + 1) );

    // Checking the second one make the first one unchecked however.
    menu->Check(MenuTestCase_First + 1, true);
    CHECK( !menu->IsChecked(MenuTestCase_First) );
    CHECK( menu->IsChecked(MenuTestCase_First + 1) );
    menu->Check(MenuTestCase_First, true);

    // Adding more radio items after a separator creates another radio group...
    menu->AppendSeparator();
    menu->AppendRadioItem(MenuTestCase_First + 2, "Radio 2");
    menu->AppendRadioItem(MenuTestCase_First + 3, "Radio 3");
    menu->AppendRadioItem(MenuTestCase_First + 4, "Radio 4");

    // ... which is independent from the first one.
    CHECK( menu->IsChecked(MenuTestCase_First) );
    CHECK( menu->IsChecked(MenuTestCase_First + 2) );

    menu->Check(MenuTestCase_First + 3, true);
    CHECK( menu->IsChecked(MenuTestCase_First + 3) );
    CHECK( !menu->IsChecked(MenuTestCase_First + 2) );

    CHECK( menu->IsChecked(MenuTestCase_First) );
    menu->Check(MenuTestCase_First + 2, true);

    // Insert an item in the middle of an existing radio group.
    menu->InsertRadioItem(4, MenuTestCase_First + 5, "Radio 5");
    CHECK( menu->IsChecked(MenuTestCase_First + 2) );
    CHECK( !menu->IsChecked(MenuTestCase_First + 5) );

    menu->Check( MenuTestCase_First + 5, true );
    CHECK( !menu->IsChecked(MenuTestCase_First + 3) );

    menu->Check( MenuTestCase_First + 3, true );

    // Prepend a couple of items before the first group.
    menu->PrependRadioItem(MenuTestCase_First + 6, "Radio 6");
    menu->PrependRadioItem(MenuTestCase_First + 7, "Radio 7");
    CHECK( !menu->IsChecked(MenuTestCase_First + 6) );
    CHECK( !menu->IsChecked(MenuTestCase_First + 7) );

    menu->Check(MenuTestCase_First + 7, true);
    CHECK( !menu->IsChecked(MenuTestCase_First + 1) );


    // Check that the last radio group still works as expected.
    menu->Check(MenuTestCase_First + 4, true);
    CHECK( !menu->IsChecked(MenuTestCase_First + 5) );
}

#ifdef __WXGTK4__

namespace
{

// Do what choosing the item with this position in its section (and there must
// be only one of them) does, using the same action as the menu shown by GTK.
// Returns false if the item is disabled or its action can't be found.
bool ActivateMenuItemAction(wxFrame* frame, wxMenu* menu, int pos)
{
    GMenuModel* const section = g_menu_model_get_item_link(
        G_MENU_MODEL(menu->GTKGetMenuModel()), 0, G_MENU_LINK_SECTION);
    if ( !section )
        return false;

    char* action = nullptr;
    g_menu_model_get_item_attribute(section, pos, "action", "s", &action);
    GVariant* const target =
        g_menu_model_get_item_attribute_value(section, pos, "target", nullptr);

    const bool ok = action &&
        gtk_widget_activate_action_variant(frame->GetHandle(), action, target);

    if ( target )
        g_variant_unref(target);
    g_free(action);
    g_object_unref(section);

    return ok;
}

} // anonymous namespace

TEST_CASE_METHOD(MenuTestCase, "Menu::DisableRadioItem", "[menu][gtk]")
{
    wxMenu* const menu = new wxMenu;
    for ( int n = 0; n < 3; ++n )
    {
        menu->AppendRadioItem(MenuTestCase_First + n,
                              wxString::Format("Radio %d", n));
    }
    m_frame->GetMenuBar()->Append(menu, "&Radio");

    EventCounter chosen(m_frame, wxEVT_MENU);

    // Only the item itself is affected.
    menu->Enable(MenuTestCase_First + 1, false);
    ActivateMenuItemAction(m_frame, menu, 1);
    CHECK( chosen.GetCount() == 0 );
    CHECK( menu->IsChecked(MenuTestCase_First) );

    CHECK( ActivateMenuItemAction(m_frame, menu, 2) );
    CHECK( chosen.GetCount() == 1 );
    CHECK( menu->IsChecked(MenuTestCase_First + 2) );
    CHECK( !menu->IsChecked(MenuTestCase_First) );

    // Choosing the same item again changes nothing.
    chosen.Clear();
    ActivateMenuItemAction(m_frame, menu, 2);
    CHECK( chosen.GetCount() == 0 );
    CHECK( menu->IsChecked(MenuTestCase_First + 2) );
}

TEST_CASE_METHOD(MenuTestCase, "Menu::AppendSubMenuWhenAttached",
                 "[menu][gtk]")
{
    wxMenu* const menu = new wxMenu;
    menu->Append(MenuTestCase_First, "Item");
    m_frame->GetMenuBar()->Append(menu, "&Dynamic");

    // The menu is in use already when it gets the submenu.
    wxMenu* const submenu = new wxMenu;
    submenu->Append(MenuTestCase_First + 1, "Item in submenu");
    wxMenuItem* const item = menu->AppendSubMenu(submenu, "Submenu");

    EventCounter chosen(m_frame, wxEVT_MENU);
    CHECK( ActivateMenuItemAction(m_frame, submenu, 0) );
    CHECK( chosen.GetCount() == 1 );

    // And it is not left behind when it is removed.
    menu->Remove(item);
    CHECK( !ActivateMenuItemAction(m_frame, submenu, 0) );
    delete item;
}

TEST_CASE_METHOD(MenuTestCase, "Menu::PopupOutlivesWindow", "[menu][gtk]")
{
    wxWindow* const win = new wxWindow(m_frame, wxID_ANY);
    m_frame->Show();
    YieldForAWhile();

    wxMenu menu;
    menu.Append(wxID_ANY, "Item");

    // This is what choosing "Close" from the menu of a window may do.
    bool opened = false;
    menu.Bind(wxEVT_MENU_OPEN, [&](wxMenuEvent&)
    {
        opened = true;
        wxTheApp->CallAfter([win]() { win->Destroy(); });
    });

    // Returning at all, without any GTK errors, is what is tested here.
    win->PopupMenu(&menu, wxPoint(5, 5));
    CHECK( opened );
}

#endif // __WXGTK4__

TEST_CASE_METHOD(MenuTestCase, "Menu::RemoveAdd", "[menu]")
{
    wxMenuBar* bar = m_frame->GetMenuBar();

    wxMenu* menu0 = bar->GetMenu(0);
    wxMenu* menu1 = bar->GetMenu(1);
    wxMenuItem* item = new wxMenuItem(menu0, MenuTestCase_Foo + 100, "t&ext\tCtrl-E");
    menu0->Insert(0, item);
    CHECK( menu0->FindItemByPosition(0) == item );
    menu0->Remove(item);
    CHECK( menu0->FindItemByPosition(0) != item );
    menu1->Insert(0, item);
    CHECK( menu1->FindItemByPosition(0) == item );
    menu1->Remove(item);
    CHECK( menu1->FindItemByPosition(0) != item );
    menu0->Insert(0, item);
    CHECK( menu0->FindItemByPosition(0) == item );
    menu0->Delete(item);
}

TEST_CASE_METHOD(MenuTestCase, "Menu::EnableBeforeAttach", "[menu]")
{
    wxMenu* menu = m_frame->GetMenuBar()->GetMenu(0);

    // Check that disabling an item not attached to any menu yet doesn't assert
    // and that it remains disabled after attaching it.
    wxMenuItem* item = new wxMenuItem(menu, MenuTestCase_Foo + 100, "Disabled");
    item->Enable(false);
    CHECK( !item->IsEnabled() );

    menu->Append(item);
    CHECK( !item->IsEnabled() );

    item->Enable();
    CHECK( item->IsEnabled() );
}

TEST_CASE_METHOD(MenuTestCase, "Menu::ChangeBitmap", "[menu]")
{
    wxMenu *menu = new wxMenu;

    wxMenuItem *item = new wxMenuItem(menu, wxID_ANY, "Item");
    menu->Append(item);

    // On Windows Vista (and later) calling SetBitmap, *after* the menu
    // item has already been added, used to result in a stack overflow:
    // [Do]SetBitmap can call GetHBitmapForMenu which will call SetBitmap
    // again etc...
    item->SetBitmap( wxBitmap(1, 1) );


    // Force owner drawn usage by having a bitmap that's wider than the
    // standard size. This results in rearranging the parent menu which
    // hasn't always worked properly and lead to a null pointer exception.
    item->SetBitmap( wxBitmap(512, 1) );

    wxDELETE(menu);
}

#if wxUSE_UIACTIONSIMULATOR

// In C++98 this class can't be defined inside Events() method, unfortunately,
// as its OnMenu() method wouldn't be usable with template Bind() then.
class MenuEventHandler : public wxEvtHandler
{
public:
    MenuEventHandler(wxWindow* win)
        : m_win(win)
    {
        m_win->Bind(wxEVT_MENU, &MenuEventHandler::OnMenu, this);

        m_event = nullptr;
    }

    virtual ~MenuEventHandler()
    {
        m_win->Unbind(wxEVT_MENU, &MenuEventHandler::OnMenu, this);

        delete m_event;
    }

    // Check that we received an event with the given ID and return the event
    // object if we did (otherwise fail the test and return nullptr).
    const wxObject* CheckGot(int expectedId)
    {
        if ( !m_event )
        {
            FAIL("Event not generated");
            return nullptr;
        }

        CHECK( m_event->GetId() == expectedId );

        const wxObject* const src = m_event->GetEventObject();

        delete m_event;
        m_event = nullptr;

        return src;
    }

    bool GotEvent() const
    {
        return m_event != nullptr;
    }

    // Throw away whatever was received, so that the next check starts clean.
    void Clear()
    {
        delete m_event;
        m_event = nullptr;
    }

private:
    void OnMenu(wxCommandEvent& event)
    {
        CHECK( !m_event );

        m_event = static_cast<wxCommandEvent*>(event.Clone());
    }

    wxWindow* const m_win;
    wxCommandEvent* m_event;
};

#endif // wxUSE_UIACTIONSIMULATOR

TEST_CASE_METHOD(MenuTestCase, "Menu::Events", "[menu]")
{
#if wxUSE_UIACTIONSIMULATOR
    if ( !EnableUITests() )
        return;

    MenuEventHandler handler(m_frame);

    // Invoke the accelerator.
    m_frame->Show();
    m_frame->SetFocus();

    // Wait for m_frame to become focused. Because (at least under wxQt when running
    // the entire test suite) the first test below would fail due to the simulation
    // starts before the frame become focused.
    WaitFor("the frame to become focused", [this]() {
        return m_frame->HasFocus();
    });

    wxUIActionSimulator sim;
    sim.KeyDown(WXK_F1);
    sim.KeyUp(WXK_F1);
    wxYield();

    INFO("Expecting event for F1");
    if ( const wxObject* const src = handler.CheckGot(MenuTestCase_Bar) )
    {
        CHECK( wxString(src->GetClassInfo()->GetClassName()) == "wxMenu" );
        CHECK( src == m_menuWithBar );
    }

    // Invoke another accelerator, it should also work.
    sim.Char('A', wxMOD_CONTROL);
    wxYield();

    INFO("Expecting event for Ctrl-A");
    handler.CheckGot(MenuTestCase_SelectAll);

    // Invoke accelerator and extra accelerators, all of them should work.
    sim.Char('U', wxMOD_CONTROL);
    wxYield();
    INFO("Expecting event for Ctrl-U");
    handler.CheckGot(MenuTestCase_ExtraAccel);

    sim.Char('V', wxMOD_CONTROL);
    wxYield();
    INFO("Expecting event for Ctrl-V");
    handler.CheckGot(MenuTestCase_ExtraAccel);

    sim.Char('W', wxMOD_CONTROL);
    wxYield();
    INFO("Expecting event for Ctrl-W");
    handler.CheckGot(MenuTestCase_ExtraAccels);

    sim.Char('T', wxMOD_CONTROL);
    wxYield();
    INFO("Expecting event for Ctrl-T");
    handler.CheckGot(MenuTestCase_ExtraAccels);

    sim.Char('W', wxMOD_CONTROL | wxMOD_SHIFT);
    wxYield();
    INFO("Expecting event for Ctrl-Shift-W");
    handler.CheckGot(MenuTestCase_ExtraAccels);

    // Now create a text control which uses the same accelerator for itself and
    // check that when the text control has focus, the accelerator does _not_
    // work.
    wxTextCtrl* const text = new wxTextCtrl(m_frame, wxID_ANY, "Testing");
    text->SetFocus();

    sim.Char('A', wxMOD_CONTROL);
    wxYield();

    CHECK( !handler.GotEvent() );

    handler.Clear();
    text->Destroy();
    wxYield();

    // The other controls embedding an editable text field bind this key for
    // themselves too, so the accelerator has to lose to each of them as well.
    // They are checked one at a time, so a failure names the control rather
    // than only the key.
    struct EditableControl
    {
        const char* name;
        wxWindow* win;
    };

    const EditableControl editable[] =
    {
#if wxUSE_COMBOBOX
        { "wxComboBox", new wxComboBox(m_frame, wxID_ANY, "Testing") },
#endif
#if wxUSE_SEARCHCTRL
        { "wxSearchCtrl", new wxSearchCtrl(m_frame, wxID_ANY, "Testing") },
#endif
#if wxUSE_SPINCTRL
        { "wxSpinCtrl", new wxSpinCtrl(m_frame, wxID_ANY, "17") },
#endif
    };

    for ( const EditableControl& c : editable )
    {
        c.win->SetFocus();
        wxYield();

        sim.Char('A', wxMOD_CONTROL);
        wxYield();

        INFO("Accelerator fired while " << c.name << " had the focus");
        CHECK( !handler.GotEvent() );

        handler.Clear();
        c.win->Destroy();
        wxYield();
    }
#endif // wxUSE_UIACTIONSIMULATOR
}

namespace
{

void VerifyAccelAssigned( wxString labelText, int keycode )
{
    const std::unique_ptr<wxAcceleratorEntry> entry(
        wxAcceleratorEntry::Create( labelText )
    );

    REQUIRE( entry );
    CHECK( entry->GetKeyCode() == keycode );
}

struct key
{
    int      keycode;
    wxString name;
    bool     skip;
};
key modKeys[] =
{
    { wxACCEL_NORMAL, "Normal", false },
    { wxACCEL_CTRL,   "Ctrl",   false },
    { wxACCEL_SHIFT,  "Shift",  false },
    { wxACCEL_ALT,    "Alt",    false }
};
/*
 The keys marked as skip below are not supported as accelerator
 keys on GTK.
 */
key specialKeys[] =
{
    { WXK_F1,               "WXK_F1",               false },
    { WXK_F2,               "WXK_F2",               false },
    { WXK_F3,               "WXK_F3",               false },
    { WXK_F4,               "WXK_F4",               false },
    { WXK_F5,               "WXK_F5",               false },
    { WXK_F6,               "WXK_F6",               false },
    { WXK_F7,               "WXK_F7",               false },
    { WXK_F8,               "WXK_F8",               false },
    { WXK_F9,               "WXK_F9",               false },
    { WXK_F10,              "WXK_F10",              false },
    { WXK_F11,              "WXK_F11",              false },
    { WXK_F12,              "WXK_F12",              false },
    { WXK_F13,              "WXK_F13",              false },
    { WXK_F14,              "WXK_F14",              false },
    { WXK_F15,              "WXK_F15",              false },
    { WXK_F16,              "WXK_F16",              false },
    { WXK_F17,              "WXK_F17",              false },
    { WXK_F18,              "WXK_F18",              false },
    { WXK_F19,              "WXK_F19",              false },
    { WXK_F20,              "WXK_F20",              false },
    { WXK_F21,              "WXK_F21",              false },
    { WXK_F22,              "WXK_F22",              false },
    { WXK_F23,              "WXK_F23",              false },
    { WXK_F24,              "WXK_F24",              false },
    { WXK_INSERT,           "WXK_INSERT",           false },
    { WXK_DELETE,           "WXK_DELETE",           false },
    { WXK_UP,               "WXK_UP",               false },
    { WXK_DOWN,             "WXK_DOWN",             false },
    { WXK_PAGEUP,           "WXK_PAGEUP",           false },
    { WXK_PAGEDOWN,         "WXK_PAGEDOWN",         false },
    { WXK_LEFT,             "WXK_LEFT",             false },
    { WXK_RIGHT,            "WXK_RIGHT",            false },
    { WXK_HOME,             "WXK_HOME",             false },
    { WXK_END,              "WXK_END",              false },
    { WXK_RETURN,           "WXK_RETURN",           false },
    { WXK_BACK,             "WXK_BACK",             false },
    { WXK_TAB,              "WXK_TAB",              true },
    { WXK_ESCAPE,           "WXK_ESCAPE",           false },
    { WXK_SPACE,            "WXK_SPACE",            false },
    { WXK_MULTIPLY,         "WXK_MULTIPLY",         false },
    { WXK_ADD,              "WXK_ADD",              true },
    { WXK_SEPARATOR,        "WXK_SEPARATOR",        true },
    { WXK_SUBTRACT,         "WXK_SUBTRACT",         true },
    { WXK_DECIMAL,          "WXK_DECIMAL",          true },
    { WXK_DIVIDE,           "WXK_DIVIDE",           true },
    { WXK_CANCEL,           "WXK_CANCEL",           false },
    { WXK_CLEAR,            "WXK_CLEAR",            false },
    { WXK_MENU,             "WXK_MENU",             false },
    { WXK_PAUSE,            "WXK_PAUSE",            false },
    { WXK_CAPITAL,          "WXK_CAPITAL",          true },
    { WXK_SELECT,           "WXK_SELECT",           false },
    { WXK_PRINT,            "WXK_PRINT",            false },
    { WXK_EXECUTE,          "WXK_EXECUTE",          false },
    { WXK_SNAPSHOT,         "WXK_SNAPSHOT",         true },
    { WXK_HELP,             "WXK_HELP",             false },
    { WXK_NUMLOCK,          "WXK_NUMLOCK",          true },
    { WXK_SCROLL,           "WXK_SCROLL",           true },
    { WXK_NUMPAD_INSERT,    "WXK_NUMPAD_INSERT",    false },
    { WXK_NUMPAD_DELETE,    "WXK_NUMPAD_DELETE",    false },
    { WXK_NUMPAD_SPACE,     "WXK_NUMPAD_SPACE",     false },
    { WXK_NUMPAD_TAB,       "WXK_NUMPAD_TAB",       true },
    { WXK_NUMPAD_ENTER,     "WXK_NUMPAD_ENTER",     false },
    { WXK_NUMPAD_F1,        "WXK_NUMPAD_F1",        false },
    { WXK_NUMPAD_F2,        "WXK_NUMPAD_F2",        false },
    { WXK_NUMPAD_F3,        "WXK_NUMPAD_F3",        false },
    { WXK_NUMPAD_F4,        "WXK_NUMPAD_F4",        false },
    { WXK_NUMPAD_HOME,      "WXK_NUMPAD_HOME",      false },
    { WXK_NUMPAD_LEFT,      "WXK_NUMPAD_LEFT",      false },
    { WXK_NUMPAD_UP,        "WXK_NUMPAD_UP",        false },
    { WXK_NUMPAD_RIGHT,     "WXK_NUMPAD_RIGHT",     false },
    { WXK_NUMPAD_DOWN,      "WXK_NUMPAD_DOWN",      false },
    { WXK_NUMPAD_PAGEUP,    "WXK_NUMPAD_PAGEUP",    false },
    { WXK_NUMPAD_PAGEDOWN,  "WXK_NUMPAD_PAGEDOWN",  false },
    { WXK_NUMPAD_END,       "WXK_NUMPAD_END",       false },
    { WXK_NUMPAD_BEGIN,     "WXK_NUMPAD_BEGIN",     false },
    { WXK_NUMPAD_EQUAL,     "WXK_NUMPAD_EQUAL",     false },
    { WXK_NUMPAD_MULTIPLY,  "WXK_NUMPAD_MULTIPLY",  false },
    { WXK_NUMPAD_ADD,       "WXK_NUMPAD_ADD",       false },
    { WXK_NUMPAD_SEPARATOR, "WXK_NUMPAD_SEPARATOR", false },
    { WXK_NUMPAD_SUBTRACT,  "WXK_NUMPAD_SUBTRACT",  false },
    { WXK_NUMPAD_DECIMAL,   "WXK_NUMPAD_DECIMAL",   false },
    { WXK_NUMPAD_DIVIDE,    "WXK_NUMPAD_DIVIDE",    false },
    { WXK_NUMPAD0,          "WXK_NUMPAD0",          false },
    { WXK_NUMPAD1,          "WXK_NUMPAD1",          false },
    { WXK_NUMPAD2,          "WXK_NUMPAD2",          false },
    { WXK_NUMPAD3,          "WXK_NUMPAD3",          false },
    { WXK_NUMPAD4,          "WXK_NUMPAD4",          false },
    { WXK_NUMPAD5,          "WXK_NUMPAD5",          false },
    { WXK_NUMPAD6,          "WXK_NUMPAD6",          false },
    { WXK_NUMPAD7,          "WXK_NUMPAD7",          false },
    { WXK_NUMPAD8,          "WXK_NUMPAD8",          false },
    { WXK_NUMPAD9,          "WXK_NUMPAD9",          false },
    { WXK_WINDOWS_LEFT,     "WXK_WINDOWS_LEFT",     true },
    { WXK_WINDOWS_RIGHT,    "WXK_WINDOWS_RIGHT",    true },
    { WXK_WINDOWS_MENU,     "WXK_WINDOWS_MENU",     false },
    { WXK_COMMAND,          "WXK_COMMAND",          true }
};

}

#if wxUSE_ACCEL && wxUSE_UIACTIONSIMULATOR

// What should the handler of the accelerator key event do.
enum class AccelAction
{
    Skip,           // Skip the event, i.e. use the default behaviour.
    Handle,         // Handle it, i.e. let the window have the key.
    Use             // Explicitly ask for the accelerator to be used.
};

// Handler for wxEVT_ACCELERATOR_KEY allowing to check the events received and
// to change what is done with them.
class AccelKeyEventHandler
{
public:
    explicit AccelKeyEventHandler(wxWindow* win, AccelAction action)
        : m_win(win),
          m_action(action)
    {
        m_win->Bind(wxEVT_ACCELERATOR_KEY,
                    &AccelKeyEventHandler::OnAccelKey, this);
    }

    ~AccelKeyEventHandler()
    {
        m_win->Unbind(wxEVT_ACCELERATOR_KEY,
                      &AccelKeyEventHandler::OnAccelKey, this);
    }

    // Return the command of the last event received and forget it.
    int GetLastCommand()
    {
        const int command = m_command;
        m_command = wxID_NONE;
        return command;
    }

private:
    void OnAccelKey(wxAcceleratorKeyEvent& event)
    {
        CHECK( m_command == wxID_NONE );

        m_command = event.GetCommand();

        switch ( m_action )
        {
            case AccelAction::Skip:
                event.Skip();
                break;

            case AccelAction::Handle:
                break;

            case AccelAction::Use:
                event.UseAccelerator();
                break;
        }
    }

    wxWindow* const m_win;
    const AccelAction m_action;

    int m_command = wxID_NONE;

    wxDECLARE_NO_COPY_CLASS(AccelKeyEventHandler);
};

TEST_CASE_METHOD(MenuTestCase, "Menu::AcceleratorKeyEvent", "[menu][accelentry]")
{
    if ( !EnableUITests() )
        return;

    m_frame->Show();

    // Note that we need a focused child window and not just the frame itself
    // because the key events are only sent to the focused window.
    wxWindow* const win = new wxWindow(m_frame, wxID_ANY);
    win->SetFocus();

    WaitFor("the window to become focused", [win]() {
        return win->HasFocus();
    });

    MenuEventHandler menuHandler(m_frame);
    wxUIActionSimulator sim;

    // Note that the accelerators used here must not involve Ctrl because it
    // corresponds to Cmd under macOS and the key combinations using it are
    // handled by the system before the application gets any key events for
    // them at all, so wxEVT_ACCELERATOR_KEY is never generated for them there.

    SECTION( "Sent for the accelerator keys only" )
    {
        AccelKeyEventHandler accelHandler(m_frame, AccelAction::Skip);

        // F1 is used by MenuTestCase_Bar accelerator.
        sim.Char(WXK_F1);
        wxYield();

        CHECK( accelHandler.GetLastCommand() == MenuTestCase_Bar );
        menuHandler.CheckGot(MenuTestCase_Bar);

        // While "Z" is not used by anything, so no event should be sent.
        sim.Char('Z');
        wxYield();

        CHECK( accelHandler.GetLastCommand() == wxID_NONE );
        CHECK( !menuHandler.GotEvent() );
    }

    SECTION( "Handling it prevents using the accelerator" )
    {
        AccelKeyEventHandler accelHandler(m_frame, AccelAction::Handle);

        sim.Char(WXK_F1);
        wxYield();

        CHECK( accelHandler.GetLastCommand() == MenuTestCase_Bar );
        CHECK( !menuHandler.GotEvent() );
    }

    // Note that a multiline text control is used here because single line
    // ones use the native field editor under macOS and so don't go through
    // the same code path as the other windows there.
    const long styleText = wxTE_MULTILINE;

    SECTION( "Text control keys are not used as accelerators" )
    {
        wxTextCtrl* const text = new wxTextCtrl(m_frame, wxID_ANY, "Testing",
                                                wxDefaultPosition,
                                                wxDefaultSize,
                                                styleText);
        text->SetFocus();
        wxYield();

        AccelKeyEventHandler accelHandler(m_frame, AccelAction::Skip);

        // Del is used for deleting the text in the control itself.
        sim.Char(WXK_DELETE);
        wxYield();

        CHECK( accelHandler.GetLastCommand() == MenuTestCase_Delete );
        CHECK( !menuHandler.GotEvent() );
    }

    SECTION( "UseAccelerator() overrides the control" )
    {
        wxTextCtrl* const text = new wxTextCtrl(m_frame, wxID_ANY, "Testing",
                                                wxDefaultPosition,
                                                wxDefaultSize,
                                                styleText);
        text->SetFocus();
        wxYield();

        AccelKeyEventHandler accelHandler(m_frame, AccelAction::Use);

        sim.Char(WXK_DELETE);
        wxYield();

        CHECK( accelHandler.GetLastCommand() == MenuTestCase_Delete );
        menuHandler.CheckGot(MenuTestCase_Delete);
    }
}

#endif // wxUSE_ACCEL && wxUSE_UIACTIONSIMULATOR

TEST_CASE( "wxMenuItemAccelEntry", "[menu][accelentry]" )
{
    wxMenu menu;

    menu.Append( wxID_ANY, "Test" );
    wxMenuItem* item = menu.FindItemByPosition( 0 );

    SECTION( "Modifier keys" )
    {
        for ( unsigned i = 0; i < WXSIZEOF(modKeys); i++ )
        {
            const key& k = modKeys[i];

            INFO( wxString::Format( "Modifier: %s",  k.name ) );
            wxAcceleratorEntry accelEntry( k.keycode, 'A' , wxID_ANY, item );
            item->SetAccel( &accelEntry );

            wxString labelText = item->GetItemLabel();
            INFO( wxString::Format( "Label text: %s", labelText ) );

            VerifyAccelAssigned( labelText, 'A' );
        }
    }

    SECTION( "Special keys" )
    {
        for ( unsigned i = 0; i < WXSIZEOF(specialKeys); i++ )
        {
            const key& k = specialKeys[i];

            if( k.skip )
                continue;

            INFO( wxString::Format( "Keycode: %s",  k.name ) );
            wxAcceleratorEntry accelEntry( wxACCEL_CTRL, k.keycode, wxID_ANY, item );
            item->SetAccel( &accelEntry );

            wxString labelText = item->GetItemLabel();
            INFO( wxString::Format( "Label text: %s", labelText ) );

            VerifyAccelAssigned( labelText, k.keycode );
        }
    }
}

TEST_CASE("wxMenuItemAccessors", "[menu]")
{
    wxMenu menu;

    wxMenuItem* const item = menu.AppendCheckItem(wxID_ANY, "Check");

    // Just check that we can call various functions.
    CHECK( !item->GetBitmapBundle().IsOk() );
    CHECK( !item->GetBitmap().IsOk() );

#ifdef __WXMSW__
    CHECK( !item->GetBitmapBundle(true).IsOk() );
    CHECK( !item->GetBitmap(true).IsOk() );
#endif // __WXMSW__
}

#endif

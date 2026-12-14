///////////////////////////////////////////////////////////////////////////////
// Name:        src/gtk/accessgtk.cpp
// Purpose:     wxAccessible implementation for wxGTK (GTK4)
// Licence:     wxWindows licence
///////////////////////////////////////////////////////////////////////////////

// ----------------------------------------------------------------------------
// headers
// ----------------------------------------------------------------------------

#include "wx/wxprec.h"

#if wxUSE_ACCESSIBILITY

#include "wx/access.h"

#ifndef WX_PRECOMP
    #include "wx/window.h"
#endif

#include "wx/vector.h"

#include "wx/gtk/private/wrapgtk.h"
#include "wx/gtk/private/win_gtk.h"
#include "wx/gtk/private/event.h"

// ----------------------------------------------------------------------------
// how the two accessibility models differ, and what follows from it
// ----------------------------------------------------------------------------
//
// wxAccessibleBase is shaped like MSAA: an assistive technology asks the
// application for a name, a role, a state, and the application answers from
// whatever it happens to know at the time. Nothing is stored anywhere, and an
// object that is never asked about costs nothing.
//
// GTK4 inverted that. It keeps the answers in a GtkATContext and expects the
// application to push new ones in when they change; the only questions it ever
// asks back are for bounds, for the tree structure, and for the platform
// states (focusable, focused, active). So:
//
//  - everything else has to be pushed, and the only moments wx knows something
//    might have changed are the wxAccessible::NotifyEvent() calls, which is
//    why this file hangs almost everything off those;
//
//  - a child of a wxAccessible is an integer, not an object, and GTK4 wants an
//    object. One is made per child id -- see wxGtkAccChild below;
//
//  - the tree is walked, not indexed: GTK asks a parent for its first child
//    and then each child for its next sibling. That would allow the objects to
//    be made only as far as a walk actually goes, which matters because
//    wxGridAccessible reports rows*cols children -- except that
//    gtk_accessible_get_next_accessible_sibling() does not call the interface
//    vfunc at all. It reads the value stored by
//    gtk_accessible_set_accessible_parent(), even though
//    gtk_accessible_get_first_accessible_child() right next to it does call
//    its vfunc. So the chain has to exist before the walk starts, and the
//    objects are made all at once the first time anything asks for them
//    (or soon after, see RequestChildren()).
//    Verified on GTK 4.14.5 by docs/gtk/probes/gtk4-a11y-virtual-child.c.

// ----------------------------------------------------------------------------
// wx vocabulary -> GTK vocabulary
// ----------------------------------------------------------------------------

namespace
{

GtkAccessibleRole wxGTKAccessibleRole(wxAccRole role)
{
    switch ( role )
    {
        case wxROLE_SYSTEM_ALERT:           return GTK_ACCESSIBLE_ROLE_ALERT;
        case wxROLE_SYSTEM_APPLICATION:     return GTK_ACCESSIBLE_ROLE_APPLICATION;
        case wxROLE_SYSTEM_BUTTONDROPDOWN:  return GTK_ACCESSIBLE_ROLE_BUTTON;
        case wxROLE_SYSTEM_BUTTONMENU:      return GTK_ACCESSIBLE_ROLE_BUTTON;
        case wxROLE_SYSTEM_CELL:            return GTK_ACCESSIBLE_ROLE_GRID_CELL;
        case wxROLE_SYSTEM_CHECKBUTTON:     return GTK_ACCESSIBLE_ROLE_CHECKBOX;
        case wxROLE_SYSTEM_COLUMNHEADER:    return GTK_ACCESSIBLE_ROLE_COLUMN_HEADER;
        case wxROLE_SYSTEM_COMBOBOX:        return GTK_ACCESSIBLE_ROLE_COMBO_BOX;
        case wxROLE_SYSTEM_DIALOG:          return GTK_ACCESSIBLE_ROLE_DIALOG;
        case wxROLE_SYSTEM_DOCUMENT:        return GTK_ACCESSIBLE_ROLE_DOCUMENT;
        case wxROLE_SYSTEM_DROPLIST:        return GTK_ACCESSIBLE_ROLE_COMBO_BOX;
        case wxROLE_SYSTEM_GRAPHIC:         return GTK_ACCESSIBLE_ROLE_IMG;
        case wxROLE_SYSTEM_GROUPING:        return GTK_ACCESSIBLE_ROLE_GROUP;
        case wxROLE_SYSTEM_LINK:            return GTK_ACCESSIBLE_ROLE_LINK;
        case wxROLE_SYSTEM_LIST:            return GTK_ACCESSIBLE_ROLE_LIST;
        case wxROLE_SYSTEM_LISTITEM:        return GTK_ACCESSIBLE_ROLE_LIST_ITEM;
        case wxROLE_SYSTEM_MENUBAR:         return GTK_ACCESSIBLE_ROLE_MENU_BAR;
        case wxROLE_SYSTEM_MENUITEM:        return GTK_ACCESSIBLE_ROLE_MENU_ITEM;
        case wxROLE_SYSTEM_MENUPOPUP:       return GTK_ACCESSIBLE_ROLE_MENU;
        case wxROLE_SYSTEM_OUTLINE:         return GTK_ACCESSIBLE_ROLE_TREE;
        case wxROLE_SYSTEM_OUTLINEITEM:     return GTK_ACCESSIBLE_ROLE_TREE_ITEM;
        case wxROLE_SYSTEM_PAGETAB:         return GTK_ACCESSIBLE_ROLE_TAB;
        case wxROLE_SYSTEM_PAGETABLIST:     return GTK_ACCESSIBLE_ROLE_TAB_LIST;
        case wxROLE_SYSTEM_PROGRESSBAR:     return GTK_ACCESSIBLE_ROLE_PROGRESS_BAR;
        case wxROLE_SYSTEM_PUSHBUTTON:      return GTK_ACCESSIBLE_ROLE_BUTTON;
        case wxROLE_SYSTEM_RADIOBUTTON:     return GTK_ACCESSIBLE_ROLE_RADIO;
        case wxROLE_SYSTEM_ROW:             return GTK_ACCESSIBLE_ROLE_ROW;
        case wxROLE_SYSTEM_ROWHEADER:       return GTK_ACCESSIBLE_ROLE_ROW_HEADER;
        case wxROLE_SYSTEM_SCROLLBAR:       return GTK_ACCESSIBLE_ROLE_SCROLLBAR;
        case wxROLE_SYSTEM_SEPARATOR:       return GTK_ACCESSIBLE_ROLE_SEPARATOR;
        case wxROLE_SYSTEM_SLIDER:          return GTK_ACCESSIBLE_ROLE_SLIDER;
        case wxROLE_SYSTEM_SPINBUTTON:      return GTK_ACCESSIBLE_ROLE_SPIN_BUTTON;
        case wxROLE_SYSTEM_STATICTEXT:      return GTK_ACCESSIBLE_ROLE_LABEL;
        case wxROLE_SYSTEM_STATUSBAR:       return GTK_ACCESSIBLE_ROLE_STATUS;
        case wxROLE_SYSTEM_TABLE:           return GTK_ACCESSIBLE_ROLE_GRID;
        case wxROLE_SYSTEM_TEXT:            return GTK_ACCESSIBLE_ROLE_TEXT_BOX;
        case wxROLE_SYSTEM_TOOLBAR:         return GTK_ACCESSIBLE_ROLE_TOOLBAR;
        case wxROLE_SYSTEM_TOOLTIP:         return GTK_ACCESSIBLE_ROLE_TOOLTIP;
        case wxROLE_SYSTEM_WINDOW:          return GTK_ACCESSIBLE_ROLE_WINDOW;

        // These have no ARIA counterpart at all: they describe parts of a
        // window that GTK4 does not model as separate objects, or MSAA
        // concepts that were never carried over.
        case wxROLE_NONE:
        case wxROLE_SYSTEM_ANIMATION:
        case wxROLE_SYSTEM_BORDER:
        case wxROLE_SYSTEM_BUTTONDROPDOWNGRID:
        case wxROLE_SYSTEM_CARET:
        case wxROLE_SYSTEM_CHARACTER:
        case wxROLE_SYSTEM_CHART:
        case wxROLE_SYSTEM_CLIENT:
        case wxROLE_SYSTEM_CLOCK:
        case wxROLE_SYSTEM_COLUMN:
        case wxROLE_SYSTEM_CURSOR:
        case wxROLE_SYSTEM_DIAGRAM:
        case wxROLE_SYSTEM_DIAL:
        case wxROLE_SYSTEM_EQUATION:
        case wxROLE_SYSTEM_GRIP:
        case wxROLE_SYSTEM_HELPBALLOON:
        case wxROLE_SYSTEM_HOTKEYFIELD:
        case wxROLE_SYSTEM_INDICATOR:
        case wxROLE_SYSTEM_PANE:
        case wxROLE_SYSTEM_PROPERTYPAGE:
        case wxROLE_SYSTEM_SOUND:
        case wxROLE_SYSTEM_TITLEBAR:
        case wxROLE_SYSTEM_WHITESPACE:
            break;
    }

    return GTK_ACCESSIBLE_ROLE_GENERIC;
}

// The ARIA name of the role a wxAccRole maps to, e.g. "grid-cell", or an
// empty string if it maps to nothing in particular.
wxString wxGTKAccessibleRoleName(wxAccRole role)
{
    const GtkAccessibleRole gtkRole = wxGTKAccessibleRole(role);
    if ( gtkRole == GTK_ACCESSIBLE_ROLE_GENERIC )
        return wxString();

    GEnumClass* const enumClass =
        static_cast<GEnumClass*>(g_type_class_ref(GTK_TYPE_ACCESSIBLE_ROLE));

    wxString name;
    if ( const GEnumValue* const value = g_enum_get_value(enumClass, gtkRole) )
        name = wxString::FromAscii(value->value_nick);

    g_type_class_unref(enumClass);

    return name;
}

// Push those parts of an MSAA state bitmask that GTK4 has a name for.
//
// The ones it does not are left out rather than approximated: an assistive
// technology that is told nothing about a state falls back on sensible
// defaults, while one that is told the wrong thing does not.
void wxGTKUpdateStates(GtkAccessible* accessible, long state)
{
    gtk_accessible_update_state(accessible,
        GTK_ACCESSIBLE_STATE_BUSY,
            (state & wxACC_STATE_SYSTEM_BUSY) != 0,
        GTK_ACCESSIBLE_STATE_DISABLED,
            (state & wxACC_STATE_SYSTEM_UNAVAILABLE) != 0,
        GTK_ACCESSIBLE_STATE_EXPANDED,
            (state & wxACC_STATE_SYSTEM_EXPANDED) != 0,
        GTK_ACCESSIBLE_STATE_HIDDEN,
            (state & wxACC_STATE_SYSTEM_INVISIBLE) != 0,
        GTK_ACCESSIBLE_STATE_PRESSED,
            (state & wxACC_STATE_SYSTEM_PRESSED)
                ? GTK_ACCESSIBLE_TRISTATE_TRUE : GTK_ACCESSIBLE_TRISTATE_FALSE,
        GTK_ACCESSIBLE_STATE_SELECTED,
            (state & wxACC_STATE_SYSTEM_SELECTED) != 0,
        -1);

    // Checked is a tristate, and "mixed" is a state of its own in MSAA.
    GtkAccessibleTristate checked;
    if ( state & wxACC_STATE_SYSTEM_MIXED )
        checked = GTK_ACCESSIBLE_TRISTATE_MIXED;
    else if ( state & wxACC_STATE_SYSTEM_CHECKED )
        checked = GTK_ACCESSIBLE_TRISTATE_TRUE;
    else
        checked = GTK_ACCESSIBLE_TRISTATE_FALSE;

    gtk_accessible_update_state(accessible,
                                GTK_ACCESSIBLE_STATE_CHECKED, checked,
                                -1);

    gtk_accessible_update_property(accessible,
        GTK_ACCESSIBLE_PROPERTY_READ_ONLY,
            (state & wxACC_STATE_SYSTEM_READONLY) != 0,
        GTK_ACCESSIBLE_PROPERTY_MULTI_SELECTABLE,
            (state & wxACC_STATE_SYSTEM_MULTISELECTABLE) != 0,
        -1);
}

// Ask an accessible for a string, pushing it only if it has one: a control
// with no help text should be reported as having none, not as having "".
void wxGTKUpdateStringProperty(GtkAccessible* accessible,
                               GtkAccessibleProperty property,
                               wxAccStatus status,
                               const wxString& value)
{
    if ( status != wxACC_OK )
        gtk_accessible_reset_property(accessible, property);
    else
        gtk_accessible_update_property(accessible, property, value.utf8_str().data(), -1);
}

// The name a window's accessibility state is found under on its widget.
const char* const wx_ACCESSIBLE_DATA = "wx-accessible";

} // anonymous namespace

// ============================================================================
// wxGtkAccChild: one child id of a wxAccessible, as a GObject
// ============================================================================

extern "C" {

struct wxGtkAccChild
{
    GObject m_object;

    // The accessible this is a child of, and which child. Both are cleared
    // when the wxAccessible goes away: GTK may still hold references to this
    // object afterwards, and it has to answer harmlessly if it does.
    wxAccessible* m_accessible;
    wxGTKAccessibleImpl* m_impl;
    int m_childId;

    GtkATContext* m_context;
    GtkAccessibleRole m_role;
};

struct wxGtkAccChildClass
{
    GObjectClass m_parent;
};

} // extern "C"

// Defined below, once wxGTKAccessibleImpl is complete.
static GtkWidget* wxGTKAccImplGetWidget(wxGTKAccessibleImpl* impl);
static wxGtkAccChild* wxGTKAccImplFindChild(wxGTKAccessibleImpl* impl, int childId);
static int wxGTKAccImplGetChildCount(wxGTKAccessibleImpl* impl);
static bool wxGTKAccImplGetBounds(wxGTKAccessibleImpl* impl, int childId,
                                  wxRect& rect);
static bool wxGTKAccImplIsFocused(wxGTKAccessibleImpl* impl, int childId);

extern "C" {

static GType wx_acc_child_get_type();

#define WX_ACC_CHILD(obj) \
    G_TYPE_CHECK_INSTANCE_CAST(obj, wx_acc_child_get_type(), wxGtkAccChild)

static GtkATContext* wx_acc_child_get_at_context(GtkAccessible* accessible)
{
    wxGtkAccChild* const child = WX_ACC_CHILD(accessible);

    if ( !child->m_context && child->m_accessible )
    {
        child->m_context = gtk_at_context_create(child->m_role, accessible,
                                                 gdk_display_get_default());
    }

    return child->m_context ? GTK_AT_CONTEXT(g_object_ref(child->m_context))
                            : nullptr;
}

static gboolean
wx_acc_child_get_platform_state(GtkAccessible* accessible,
                                GtkAccessiblePlatformState state)
{
    wxGtkAccChild* const child = WX_ACC_CHILD(accessible);

    if ( !child->m_impl )
        return FALSE;

    switch ( state )
    {
        case GTK_ACCESSIBLE_PLATFORM_STATE_FOCUSABLE:
            // Anything that can be reached with the keyboard inside a control
            // is focusable in the sense the AT means; wx has no way to say
            // otherwise about a child id.
            return TRUE;

        case GTK_ACCESSIBLE_PLATFORM_STATE_FOCUSED:
            return wxGTKAccImplIsFocused(child->m_impl, child->m_childId);

        case GTK_ACCESSIBLE_PLATFORM_STATE_ACTIVE:
            return FALSE;
    }

    return FALSE;
}

static GtkAccessible* wx_acc_child_get_accessible_parent(GtkAccessible* accessible)
{
    wxGtkAccChild* const child = WX_ACC_CHILD(accessible);

    if ( !child->m_impl )
        return nullptr;

    GtkWidget* const widget = wxGTKAccImplGetWidget(child->m_impl);

    return widget ? GTK_ACCESSIBLE(g_object_ref(widget)) : nullptr;
}

static GtkAccessible* wx_acc_child_get_first_accessible_child(GtkAccessible*)
{
    // wxAccessible child ids are one level deep.
    return nullptr;
}

static GtkAccessible* wx_acc_child_get_next_accessible_sibling(GtkAccessible* accessible)
{
    wxGtkAccChild* const child = WX_ACC_CHILD(accessible);

    if ( !child->m_impl )
        return nullptr;

    const int next = child->m_childId + 1;
    if ( next > wxGTKAccImplGetChildCount(child->m_impl) )
        return nullptr;

    wxGtkAccChild* const sibling = wxGTKAccImplFindChild(child->m_impl, next);

    return sibling ? GTK_ACCESSIBLE(g_object_ref(sibling)) : nullptr;
}

static gboolean wx_acc_child_get_bounds(GtkAccessible* accessible,
                                        int* x, int* y, int* width, int* height)
{
    wxGtkAccChild* const child = WX_ACC_CHILD(accessible);

    if ( !child->m_impl )
        return FALSE;

    wxRect rect;
    if ( !wxGTKAccImplGetBounds(child->m_impl, child->m_childId, rect) )
        return FALSE;

    *x = rect.x;
    *y = rect.y;
    *width = rect.width;
    *height = rect.height;

    return TRUE;
}

static void wx_acc_child_accessible_init(void* g_iface, void*)
{
    GtkAccessibleInterface* const iface = static_cast<GtkAccessibleInterface*>(g_iface);

    iface->get_at_context = wx_acc_child_get_at_context;
    iface->get_platform_state = wx_acc_child_get_platform_state;
    iface->get_accessible_parent = wx_acc_child_get_accessible_parent;
    iface->get_first_accessible_child = wx_acc_child_get_first_accessible_child;
    iface->get_next_accessible_sibling = wx_acc_child_get_next_accessible_sibling;
    iface->get_bounds = wx_acc_child_get_bounds;
}

// GtkAccessible declares an "accessible-role" property, and GObject requires
// every implementer of an interface to install the interface's properties.
// Without this the object is constructed with a warning and never gets a role.
enum { WX_ACC_CHILD_PROP_ROLE = 1 };

static void wx_acc_child_get_property(GObject* object, guint id,
                                      GValue* value, GParamSpec* pspec)
{
    switch ( id )
    {
        case WX_ACC_CHILD_PROP_ROLE:
            g_value_set_enum(value, WX_ACC_CHILD(object)->m_role);
            break;

        default:
            G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
    }
}

static void wx_acc_child_set_property(GObject* object, guint id,
                                      const GValue* value, GParamSpec* pspec)
{
    switch ( id )
    {
        case WX_ACC_CHILD_PROP_ROLE:
            WX_ACC_CHILD(object)->m_role = GtkAccessibleRole(g_value_get_enum(value));
            break;

        default:
            G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
    }
}

static void wx_acc_child_dispose(GObject* object)
{
    wxGtkAccChild* const child = WX_ACC_CHILD(object);

    g_clear_object(&child->m_context);

    G_OBJECT_CLASS(g_type_class_peek_parent(G_OBJECT_GET_CLASS(object)))
        ->dispose(object);
}

static void wx_acc_child_class_init(void* g_class, void*)
{
    GObjectClass* const gobject_class = G_OBJECT_CLASS(g_class);

    gobject_class->dispose = wx_acc_child_dispose;
    gobject_class->get_property = wx_acc_child_get_property;
    gobject_class->set_property = wx_acc_child_set_property;

    g_object_class_override_property(gobject_class, WX_ACC_CHILD_PROP_ROLE,
                                     "accessible-role");
}

static GType wx_acc_child_get_type()
{
    static GType type;
    if ( type == 0 )
    {
        const GTypeInfo info = {
            sizeof(wxGtkAccChildClass),
            nullptr, nullptr,
            wx_acc_child_class_init,
            nullptr, nullptr,
            sizeof(wxGtkAccChild), 0,
            nullptr, nullptr
        };

        type = g_type_register_static(G_TYPE_OBJECT, "wxGtkAccChild",
                                      &info, GTypeFlags(0));

        const GInterfaceInfo iface_info = {
            wx_acc_child_accessible_init, nullptr, nullptr
        };
        g_type_add_interface_static(type, GTK_TYPE_ACCESSIBLE, &iface_info);
    }

    return type;
}

} // extern "C"

// ============================================================================
// wxGTKAccessibleImpl
// ============================================================================

class wxGTKAccessibleImpl
{
public:
    explicit wxGTKAccessibleImpl(wxAccessible* acc)
        : m_acc(acc)
    {
    }

    ~wxGTKAccessibleImpl()
    {
        Detach();
    }

    // The widget this accessible speaks for, or null if it has no window yet.
    GtkWidget* GetWidget()
    {
        wxWindow* const win = m_acc->GetWindow();
        if ( !win )
            return nullptr;

        GtkWidget* const widget = win->GetConnectWidget();
        if ( widget != m_widget )
        {
            ClearWidgetData();

            m_widget = widget;
            if ( m_widget )
            {
                g_object_set_data(G_OBJECT(m_widget), wx_ACCESSIBLE_DATA, this);
                g_object_add_weak_pointer(G_OBJECT(m_widget),
                                          reinterpret_cast<gpointer*>(&m_widget));
            }
        }

        return m_widget;
    }

    // The accessible to ask about childId, and the id to ask it about.
    //
    // MSAA lets a child id be answered either by the object it belongs to or
    // by an object of the child's own, and wxGrid uses both: wxGridAccessible
    // answers GetChildCount() itself but hands out a wxGridCellAccessible for
    // everything about a particular cell. That object is transient -- wxGrid
    // rebuilds it whenever a different cell is asked about -- so it is looked
    // up again for every question and never stored.
    wxAccessible* QueryTarget(int childId, int* askId)
    {
        wxAccessible* child = nullptr;
        if ( m_acc->GetChild(childId, &child) == wxACC_OK && child &&
                child != m_acc )
        {
            *askId = wxACC_SELF;
            return child;
        }

        *askId = childId;
        return m_acc;
    }

    bool GetChildBounds(int childId, wxRect& rect)
    {
        int askId;
        wxAccessible* const target = QueryTarget(childId, &askId);

        if ( target->GetLocation(rect, askId) != wxACC_OK )
            return false;

        wxWindow* const win = m_acc->GetWindow();
        if ( !win )
            return false;

        // wx reports screen coordinates, GTK wants them relative to the
        // parent, i.e. the widget, whose client area starts inside its
        // border.
        const GtkBorder border = wxGTKImpl::wxGTKGetClientBorder(win);
        rect.SetPosition(win->ScreenToClient(rect.GetTopLeft()) +
                         win->GetClientAreaOrigin() +
                         wxPoint(border.left, border.top));

        return true;
    }

    bool IsChildFocused(int childId)
    {
        int focusedId = 0;
        wxAccessible* focusedChild = nullptr;
        if ( m_acc->GetFocus(&focusedId, &focusedChild) != wxACC_OK )
            return false;

        return focusedId == childId;
    }

    int GetChildCount()
    {
        int count = 0;
        if ( m_acc->GetChildCount(&count) != wxACC_OK )
            return 0;

        return count;
    }

    // The object standing for childId if it has been made, without making it.
    //
    // This is what anything GTK calls must use. GTK asks for children while it
    // is realizing the parent's AT context, and making one there means
    // gtk_accessible_set_accessible_parent(), which realizes that same context
    // again from inside its own realization: the AT-SPI backend then registers
    // the object twice and writes past the end of its data, which surfaces
    // much later as a heap corruption abort when the window is destroyed.
    wxGtkAccChild* FindChild(int childId) const
    {
        if ( childId < 1 )
            return nullptr;

        const size_t index = size_t(childId - 1);
        return index < m_children.size() ? m_children[index] : nullptr;
    }

    // Whether the sibling chain is there for the number of children the
    // wxAccessible reports now.
    bool HasChildren()
    {
        return m_builtChildCount > 0 && m_builtChildCount == GetChildCount();
    }

    // Build the chain for a GTK call asking for the first child: right away
    // if that is safe, otherwise from the event loop.
    //
    // Making a child realizes the widget's AT context, which is harmless once
    // it is realized and fatal while GTK is still realizing it -- see
    // FindChild(). GTK marks a context realized only after its realization
    // has finished, so "not realized yet" covers both "never asked" and "being
    // realized right now", and only the first is safe; the event loop is
    // where both are. Once the chain is built from there, GTK tells an
    // assistive technology that the children changed, so the walk that found
    // none sees them the next time.
    //
    // GTK's test backend (GTK_A11Y=test) never realizes anything by walking
    // the tree, so there building right away is always safe -- and needed,
    // since nothing there ever realizes a context that is merely asked about.
    void RequestChildren()
    {
        if ( m_building || HasChildren() )
            return;

        if ( IsSafeToBuildNow() )
        {
            EnsureChildren();
            return;
        }

        if ( !m_buildSource )
            m_buildSource = g_idle_add(&wxGTKAccessibleImpl::BuildChildren, this);
    }

    // Make, or find, the object standing for childId.
    wxGtkAccChild* GetChild(int childId)
    {
        if ( childId < 1 )
            return nullptr;

        const size_t index = size_t(childId - 1);
        if ( m_children.size() <= index )
            m_children.resize(index + 1, nullptr);

        if ( !m_children[index] )
        {
            int askId;
            wxAccRole role = wxROLE_NONE;
            if ( QueryTarget(childId, &askId)->GetRole(askId, &role) != wxACC_OK )
                role = wxROLE_NONE;

            wxGtkAccChild* const child = WX_ACC_CHILD(
                g_object_new(wx_acc_child_get_type(), nullptr));

            child->m_accessible = m_acc;
            child->m_impl = this;
            child->m_childId = childId;
            child->m_role = wxGTKAccessibleRole(role);

            m_children[index] = child;

            if ( GtkWidget* const widget = GetWidget() )
            {
                // The parent and the next sibling are given in one call
                // because giving them separately, with
                // gtk_accessible_update_next_accessible_sibling(), drops a
                // reference on the parent widget -- see
                // docs/gtk/probes/gtk4-a11y-virtual-child.c. The sibling is
                // null because it is answered by a vfunc instead: siblings
                // are made as the walk reaches them, not in advance.
                gtk_accessible_set_accessible_parent(GTK_ACCESSIBLE(child),
                                                     GTK_ACCESSIBLE(widget),
                                                     nullptr);
            }

            UpdateChild(childId);
        }

        return m_children[index];
    }

    // Build the whole sibling chain, back to front so that each child can be
    // given its successor when its parent is set: the two-argument form of
    // gtk_accessible_set_accessible_parent() is the only safe way to say what
    // comes next -- see the comment in GetChild().
    //
    // Nothing is built until an assistive technology first walks the tree, but
    // once it does, all of it is. That is GTK's requirement rather than a
    // choice: see the note at the top of this file. Called from the event
    // loop, or once the widget's AT context is realized: see RequestChildren().
    void EnsureChildren()
    {
        const int count = GetChildCount();
        if ( count < 1 )
            return;

        GtkWidget* const widget = GetWidget();
        if ( !widget )
            return;

        // Making the children makes GTK walk them, and the walk asks for the
        // first child again before the chain is complete.
        m_building = true;

        for ( int childId = count; childId >= 1; childId-- )
        {
            wxGtkAccChild* const child = GetChild(childId);
            if ( !child )
                continue;

            wxGtkAccChild* const next = childId < count ? GetChild(childId + 1)
                                                        : nullptr;

            gtk_accessible_set_accessible_parent(
                GTK_ACCESSIBLE(child),
                GTK_ACCESSIBLE(widget),
                next ? GTK_ACCESSIBLE(next) : nullptr);
        }

        m_building = false;
        m_builtChildCount = count;
    }

    // Copy what the wxAccessible says about childId into GTK's cache.
    void UpdateChild(int childId)
    {
        if ( childId < 1 )
            return;

        const size_t index = size_t(childId - 1);
        if ( index >= m_children.size() || !m_children[index] )
            return;

        wxGtkAccChild* const child = m_children[index];

        // Everything is asked before anything is pushed, and the object to ask
        // is looked up again for every question. Both pushing a change and
        // answering a question can make GTK walk the tree, the walk asks about
        // other children, and wxGrid answers those with a new object that
        // replaces -- and deletes -- the one asked before.
        int askId;

        wxString name;
        const wxAccStatus nameStatus =
            QueryTarget(childId, &askId)->GetName(askId, &name);

        wxString description;
        const wxAccStatus descriptionStatus =
            QueryTarget(childId, &askId)->GetDescription(askId, &description);

        wxString shortcut;
        const wxAccStatus shortcutStatus =
            QueryTarget(childId, &askId)->GetKeyboardShortcut(askId, &shortcut);

        long state = 0;
        const bool hasState =
            QueryTarget(childId, &askId)->GetState(askId, &state) == wxACC_OK;

        GtkAccessible* const accessible = GTK_ACCESSIBLE(child);

        wxGTKUpdateStringProperty(accessible,
                                  GTK_ACCESSIBLE_PROPERTY_LABEL,
                                  nameStatus, name);
        wxGTKUpdateStringProperty(accessible,
                                  GTK_ACCESSIBLE_PROPERTY_DESCRIPTION,
                                  descriptionStatus, description);
        wxGTKUpdateStringProperty(accessible,
                                  GTK_ACCESSIBLE_PROPERTY_KEY_SHORTCUTS,
                                  shortcutStatus, shortcut);
        if ( hasState )
            wxGTKUpdateStates(accessible, state);
    }

    // Copy what the wxAccessible says about the window itself.
    void UpdateSelf()
    {
        GtkWidget* const widget = GetWidget();
        if ( !widget )
            return;

        GtkAccessible* const accessible = GTK_ACCESSIBLE(widget);

        wxAccRole role = wxROLE_NONE;
        if ( m_acc->GetRole(wxACC_SELF, &role) == wxACC_OK )
        {
            // The widget's own role cannot be set here. It is a GObject
            // property, not an accessible attribute, and GTK refuses to change
            // it once the widget has an AT context -- which a wx window
            // already has by the time an application attaches a wxAccessible
            // to it, so every attempt is a g_critical() and no change.
            //
            // The role description is the ARIA way of saying what something is
            // when the role itself cannot say it, so the role's own name goes
            // there instead. Children are not affected: their objects are made
            // here, and their roles are set when their contexts are.
            const wxString roleName = wxGTKAccessibleRoleName(role);
            wxGTKUpdateStringProperty(accessible,
                                      GTK_ACCESSIBLE_PROPERTY_ROLE_DESCRIPTION,
                                      roleName.empty() ? wxACC_NOT_SUPPORTED
                                                       : wxACC_OK,
                                      roleName);
        }

        // The name set with wxWindow::SetAccessibleName() takes precedence
        // over anything else, but only for the object itself and not its
        // children.
        wxString name = m_acc->GetNameOverride();
        const wxAccStatus nameStatus = name.empty()
                                        ? m_acc->GetName(wxACC_SELF, &name)
                                        : wxACC_OK;
        wxGTKUpdateStringProperty(accessible, GTK_ACCESSIBLE_PROPERTY_LABEL,
                                  nameStatus, name);

        wxString description;
        wxGTKUpdateStringProperty(accessible, GTK_ACCESSIBLE_PROPERTY_DESCRIPTION,
                                  m_acc->GetDescription(wxACC_SELF, &description),
                                  description);

        long state = 0;
        if ( m_acc->GetState(wxACC_SELF, &state) == wxACC_OK )
            wxGTKUpdateStates(accessible, state);
    }

    // GTK4 has no way to say "this child now has the focus" -- focus is one of
    // the platform states, which are pulled and never pushed. The ARIA way to
    // say it for a composite widget is to point the widget at the item that
    // currently stands in for it, which is what this does.
    void UpdateFocus()
    {
        GtkWidget* const widget = GetWidget();
        if ( !widget )
            return;

        int childId = 0;
        wxAccessible* childObject = nullptr;
        if ( m_acc->GetFocus(&childId, &childObject) != wxACC_OK )
            return;

        if ( childId > 0 )
        {
            if ( wxGtkAccChild* const child = GetChild(childId) )
            {
                gtk_accessible_update_relation(
                    GTK_ACCESSIBLE(widget),
                    GTK_ACCESSIBLE_RELATION_ACTIVE_DESCENDANT,
                    GTK_ACCESSIBLE(child),
                    -1);
                return;
            }
        }

        gtk_accessible_reset_relation(GTK_ACCESSIBLE(widget),
                                      GTK_ACCESSIBLE_RELATION_ACTIVE_DESCENDANT);
    }

    void Update(int objectId)
    {
        if ( objectId == wxACC_SELF )
            UpdateSelf();
        else
            UpdateChild(objectId);
    }

    void UpdateAll()
    {
        UpdateSelf();

        // Children are refreshed as they are visited rather than all at once:
        // the ones that were never materialised have nothing to refresh, and
        // the ones that were are few.
        for ( size_t n = 0; n < m_children.size(); n++ )
        {
            if ( m_children[n] )
                UpdateChild(int(n) + 1);
        }

        UpdateFocus();
    }

    void Detach()
    {
        if ( m_buildSource )
        {
            g_source_remove(m_buildSource);
            m_buildSource = 0;
        }
        m_builtChildCount = 0;

        // Taken out of m_children before any is released: releasing one can
        // make GTK walk the tree, and the walk must not find the others.
        wxVector<wxGtkAccChild*> children;
        children.swap(m_children);

        // Nor may the widget go on pointing at one of them.
        if ( m_widget && !children.empty() )
        {
            gtk_accessible_reset_relation(
                GTK_ACCESSIBLE(m_widget),
                GTK_ACCESSIBLE_RELATION_ACTIVE_DESCENDANT);
        }

        for ( wxGtkAccChild* const child : children )
        {
            if ( child )
            {
                // GTK may still hold a reference to this: leave it able to
                // answer, just with nothing to say.
                child->m_accessible = nullptr;
                child->m_impl = nullptr;
                g_object_unref(child);
            }
        }

        ClearWidgetData();
    }

private:
    bool IsSafeToBuildNow()
    {
        GtkWidget* const widget = GetWidget();
        if ( !widget )
            return false;

        GtkATContext* const context =
            gtk_accessible_get_at_context(GTK_ACCESSIBLE(widget));
        if ( !context )
            return false;

        gboolean realized = FALSE;
        if ( g_object_class_find_property(G_OBJECT_GET_CLASS(context),
                                          "realized") )
            g_object_get(context, "realized", &realized, nullptr);

        // Not public API, so known by name only.
        const GType testType = g_type_from_name("GtkTestATContext");
        const bool isTest = testType &&
                            G_TYPE_CHECK_INSTANCE_TYPE(context, testType);

        g_object_unref(context);

        return realized || isTest;
    }

    static gboolean BuildChildren(gpointer data)
    {
        wxGTKAccessibleImpl* const self = static_cast<wxGTKAccessibleImpl*>(data);

        // Cleared only afterwards: building the chain makes GTK ask for the
        // children again, and that must not queue a second build.
        self->EnsureChildren();
        self->m_buildSource = 0;

        return G_SOURCE_REMOVE;
    }

    void ClearWidgetData()
    {
        if ( !m_widget )
            return;

        if ( g_object_get_data(G_OBJECT(m_widget), wx_ACCESSIBLE_DATA) == this )
            g_object_set_data(G_OBJECT(m_widget), wx_ACCESSIBLE_DATA, nullptr);

        g_object_remove_weak_pointer(G_OBJECT(m_widget),
                                     reinterpret_cast<gpointer*>(&m_widget));
        m_widget = nullptr;
    }

    wxAccessible* const m_acc;
    wxVector<wxGtkAccChild*> m_children;

    // How many children EnsureChildren() last chained together, or 0.
    int m_builtChildCount = 0;

    // The idle source that will build the chain, or 0 if none is pending.
    guint m_buildSource = 0;

    // Whether EnsureChildren() is running.
    bool m_building = false;

    // Weak: the widget can be destroyed while the wxAccessible is still alive.
    GtkWidget* m_widget = nullptr;

    wxDECLARE_NO_COPY_CLASS(wxGTKAccessibleImpl);
};

static GtkWidget* wxGTKAccImplGetWidget(wxGTKAccessibleImpl* impl)
{
    return impl->GetWidget();
}

static wxGtkAccChild* wxGTKAccImplFindChild(wxGTKAccessibleImpl* impl, int childId)
{
    return impl->FindChild(childId);
}

static int wxGTKAccImplGetChildCount(wxGTKAccessibleImpl* impl)
{
    return impl->GetChildCount();
}

static bool wxGTKAccImplGetBounds(wxGTKAccessibleImpl* impl, int childId,
                                  wxRect& rect)
{
    return impl->GetChildBounds(childId, rect);
}

static bool wxGTKAccImplIsFocused(wxGTKAccessibleImpl* impl, int childId)
{
    return impl->IsChildFocused(childId);
}

// ============================================================================
// what wxPizza asks for: the virtual children of the window it backs
// ============================================================================

extern "C" {

GtkAccessible* wxGTKPizzaGetFirstAccessibleChild(GtkWidget* widget)
{
    wxGTKAccessibleImpl* const impl = static_cast<wxGTKAccessibleImpl*>(
        g_object_get_data(G_OBJECT(widget), wx_ACCESSIBLE_DATA));

    // No wxAccessible attached, or one that describes no children: the widget
    // keeps whatever accessible children GTK finds for it by itself.
    if ( !impl || impl->GetChildCount() < 1 )
        return nullptr;

    impl->RequestChildren();

    wxGtkAccChild* const child = impl->FindChild(1);

    return child ? GTK_ACCESSIBLE(g_object_ref(child)) : nullptr;
}

} // extern "C"

// ============================================================================
// wxAccessible
// ============================================================================

wxAccessible::wxAccessible(wxWindow* win)
    : wxAccessibleBase(win),
      m_impl(new wxGTKAccessibleImpl(this))
{
}

wxAccessible::~wxAccessible()
{
    delete m_impl;
}

void wxAccessible::Update()
{
    m_impl->UpdateAll();
}

/* static */
void wxAccessible::NotifyEvent(int eventType, wxWindow* window,
                               wxAccObject WXUNUSED(objectType), int objectId)
{
    if ( !window )
        return;

    // Except when the window is going away: whatever describes it has nothing
    // more to describe, and making one now would ask a window that is half
    // destructed what it is -- wxGrid reports this from its destructor, after
    // deleting its own wxAccessible.
    if ( eventType == wxACC_EVENT_OBJECT_DESTROY )
    {
        if ( wxAccessible* const acc = window->GetAccessible() )
            acc->m_impl->Detach();
        return;
    }

    // Not GetAccessible(): a control that describes itself does so by
    // overriding CreateAccessible(), and nothing under GTK4 asks for the
    // result. wxMSW gets that call from the platform, when an assistive
    // technology sends WM_GETOBJECT; GTK4 has no equivalent, and its
    // accessibility data has to be there before anything comes looking. The
    // first event a control reports is the earliest moment to build it.
    wxAccessible* const acc = window->GetOrCreateAccessible();
    if ( !acc )
        return;

    switch ( eventType )
    {
        case wxACC_EVENT_OBJECT_FOCUS:
            acc->m_impl->UpdateFocus();
            break;

        case wxACC_EVENT_OBJECT_DESTROY:
            // Handled above, without creating anything.
            break;

        case wxACC_EVENT_OBJECT_CREATE:
            // Queued rather than done here, unlike the two below. This event
            // is sent from a base class Create(), so the most derived one has
            // not returned yet and the control cannot answer questions about
            // itself: a wxDataViewCtrl is associated with its model by the
            // class deriving from it, after wxDataViewCtrl::Create() is done,
            // and asking a model-less one for its role dereferences null.
            // Not a dataview problem either -- any control that finishes
            // itself after its base Create() returns can be asked too early
            // in the same way.
            // Anything reading this comes through the event loop, which does
            // not run until construction has finished, so nothing can look
            // before the queued call has caught up.
            window->CallAfter([window]()
                {
                    if ( wxAccessible* const later = window->GetAccessible() )
                    {
                        later->m_impl->Detach();
                        later->m_impl->UpdateAll();
                    }
                });
            break;

        case wxACC_EVENT_OBJECT_REORDER:
        case wxACC_EVENT_OBJECT_PARENTCHANGE:
            // The shape of the tree changed, so nothing already handed out can
            // be trusted. GTK 4.14 has no way to say so -- there is no
            // equivalent of MSAA's "the children changed" -- so the objects
            // are rebuilt and an assistive technology will see the new ones
            // the next time it walks.  Unlike the creation above, these two
            // reach a control that has been alive for a while, so asking it
            // about itself is safe.
            acc->m_impl->Detach();
            acc->m_impl->UpdateAll();
            break;

        case wxACC_EVENT_OBJECT_SELECTIONWITHIN:
            acc->m_impl->UpdateAll();
            break;

        default:
            acc->m_impl->Update(objectId);
            break;
    }
}

#endif // wxUSE_ACCESSIBILITY

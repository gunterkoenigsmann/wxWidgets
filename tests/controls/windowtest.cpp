///////////////////////////////////////////////////////////////////////////////
// Name:        tests/controls/windowtest.cpp
// Purpose:     wxWindow unit test
// Author:      Steven Lamerton
// Created:     2010-07-10
// Copyright:   (c) 2010 Steven Lamerton
//              (c) 2026 wxWidgets development team
///////////////////////////////////////////////////////////////////////////////

#include "testprec.h"

#ifndef WX_PRECOMP
    #include "wx/app.h"
    #include "wx/window.h"
    #include "wx/button.h"
    #include "wx/panel.h"
    #include "wx/sizer.h"
    #include "wx/stattext.h"
    #include "wx/textctrl.h"
#endif // WX_PRECOMP

#include "asserthelper.h"
#include "testableframe.h"
#include "testwindow.h"
#include "testpaint.h"
#include "waitfor.h"

#include "wx/uiaction.h"
#include "wx/caret.h"
#include "wx/cshelp.h"
#include "wx/dcclient.h"
#include "wx/overlay.h"
#include "wx/frame.h"
#include "wx/panel.h"
#include "wx/stattext.h"
#include "wx/stopwatch.h"
#include "wx/textctrl.h"
#include "wx/richtooltip.h"
#include "wx/timer.h"

#include "wx/tooltip.h"
#include "wx/wupdlock.h"

#if wxUSE_SCROLLBAR
    #include "wx/scrolwin.h"
#endif // wxUSE_SCROLLBAR

#ifdef __WXGTK__
    #include "wx/gtk/private/backend.h"
#endif // __WXGTK__

#if defined(__WXMSW__) && wxUSE_ACCESSIBILITY
    #include "wx/msw/private.h"
    #include "wx/msw/ole/oleutils.h"
    #include <oleacc.h>
#endif // __WXMSW__ && wxUSE_ACCESSIBILITY


#ifdef __WXGTK4__
    #include "wx/button.h"
    #include "wx/choice.h"
    #include "wx/listbox.h"
    #include "wx/popupwin.h"
    #include "wx/scrolbar.h"
    #include "wx/scrolwin.h"
    #include "wx/slider.h"
    #include "wx/gtk/private/wrapgtk.h"
    #include "wx/gtk/private/win_gtk.h"
    #include "wx/private/access.h"
    #include "wx/listctrl.h"
    #include "wx/statusbr.h"

#endif // __WXGTK4__

class WindowTestCase
{
public:
    WindowTestCase()
        : m_window(new wxWindow(wxTheApp->GetTopWindow(), wxID_ANY))
    {
    #ifdef __WXGTK3__
        // Without this, when running this test suite solo it succeeds,
        // but not when running it together with the other tests !!
        // Not needed when run under Xvfb display.
        YieldForAWhile();
    #endif
    }

    ~WindowTestCase()
    {
        wxTheApp->GetTopWindow()->DestroyChildren();
    }

protected:
    wxWindow* const m_window;

    wxDECLARE_NO_COPY_CLASS(WindowTestCase);
};

#if wxUSE_HELP
class ContextHelpCaptureLostTester : public wxWindow
{
public:
    ContextHelpCaptureLostTester(wxWindow* parent)
        : wxWindow(parent, wxID_ANY)
    {
    }

    void SimulateCaptureLost()
    {
        DoReleaseMouse();
        NotifyCaptureLost();
    }
};

// Allows checking whether the context help mode is still active.
class ContextHelpTester : public wxContextHelp
{
public:
    explicit ContextHelpTester(wxWindow* win)
        : wxContextHelp(win, false)
    {
    }

    bool IsInHelp() const { return m_inHelp; }
};

class ContextHelpCaptureLostState : public wxEvtHandler
{
public:
    ContextHelpCaptureLostState(ContextHelpCaptureLostTester* win,
                                const ContextHelpTester& contextHelp)
        : m_win(win),
          m_contextHelp(contextHelp),
          m_captureLostTimer(this),
          m_fallbackTimer(this)
    {
        Bind(wxEVT_TIMER, &ContextHelpCaptureLostState::OnTimer, this);
    }

    void Start()
    {
        m_captureLostTimer.StartOnce(1);
    }

    void Done()
    {
        m_done = true;
        m_captureLostTimer.Stop();
        m_fallbackTimer.Stop();
    }

    bool WasCaptureLostSent() const { return m_captureLostSent; }
    bool WasFallbackUsed() const { return m_fallbackUsed; }

private:
    void OnTimer(wxTimerEvent& event)
    {
        if ( m_done )
            return;

        if ( &event.GetTimer() == &m_captureLostTimer )
        {
            m_captureLostSent = true;
            m_win->SimulateCaptureLost();
            m_fallbackTimer.StartOnce(100);
            return;
        }

        // Under some ports (notably wxQt) the timer can fire before control
        // returns from wxContextHelp::EventLoop() even if the context help
        // mode had been already ended, so check for this.
        if ( !m_contextHelp.IsInHelp() )
            return;

        m_fallbackUsed = true;

        wxKeyEvent eventKey(wxEVT_KEY_DOWN);
        eventKey.SetEventObject(m_win);
        m_win->GetEventHandler()->ProcessEvent(eventKey);
    }

    ContextHelpCaptureLostTester* const m_win;
    const ContextHelpTester& m_contextHelp;
    wxTimer m_captureLostTimer;
    wxTimer m_fallbackTimer;
    bool m_done = false;
    bool m_captureLostSent = false;
    bool m_fallbackUsed = false;
};
#endif // wxUSE_HELP

#if wxUSE_SCROLLBAR

class ScrollCountingWindow : public wxScrolledWindow
{
public:
    ScrollCountingWindow(wxWindow* parent)
        : wxScrolledWindow(parent, wxID_ANY, wxDefaultPosition, wxSize(100, 100))
    {
        SetScrollRate(10, 10);
        SetVirtualSize(1000, 1000);
        ResetScrollWindowCalls();
    }

    virtual void ScrollWindow(int dx, int dy,
                              const wxRect* rect = nullptr) override
    {
        wxUnusedVar(rect);

        m_scrollWindowCallCount++;
        m_lastScrollWindowDelta = wxPoint(dx, dy);
        m_lastScrollWindowViewStart = GetViewStart();
    }

    void ResetScrollWindowCalls()
    {
        m_scrollWindowCallCount = 0;
        m_lastScrollWindowDelta = wxPoint();
        m_lastScrollWindowViewStart = wxDefaultPosition;
    }

    int GetScrollWindowCallCount() const { return m_scrollWindowCallCount; }

    wxPoint GetLastScrollWindowDelta() const { return m_lastScrollWindowDelta; }

    // Return the view start as it was during the last ScrollWindow() call.
    wxPoint GetLastScrollWindowViewStart() const
    {
        return m_lastScrollWindowViewStart;
    }

private:
    int m_scrollWindowCallCount = 0;
    wxPoint m_lastScrollWindowDelta;
    wxPoint m_lastScrollWindowViewStart;
};

#endif // wxUSE_SCROLLBAR

static void DoTestShowHideEvent(wxWindow* window)
{
    EventCounter show(window, wxEVT_SHOW);

    CHECK(window->IsShown());

    window->Show(false);

    CHECK(!window->IsShown());

    window->Show();

    CHECK(window->IsShown());

    CHECK( show.GetCount() == 2 );
}

#if wxUSE_SCROLLBAR

TEST_CASE_METHOD(WindowTestCase, "Window::ScrolledWindowPhysicalScrolling",
                 "[window][scroll]")
{
    auto win = make_unique<ScrollCountingWindow>(wxTheApp->GetTopWindow());

    win->EnableScrolling(false, false);
    win->Scroll(1, 2);

    CHECK( win->GetViewStart() == wxPoint(1, 2) );
    CHECK( win->GetScrollWindowCallCount() == 0 );

    win->Scroll(0, 0);
    win->EnableScrolling(true, false);
    win->ResetScrollWindowCalls();

    win->Scroll(1, 2);

    CHECK( win->GetViewStart() == wxPoint(1, 2) );
    REQUIRE( win->GetScrollWindowCallCount() == 1 );
    CHECK( win->GetLastScrollWindowDelta() == wxPoint(-10, 0) );
}

TEST_CASE_METHOD(WindowTestCase, "Window::ScrolledWindowViewStart",
                 "[window][scroll]")
{
    auto win = make_unique<ScrollCountingWindow>(wxTheApp->GetTopWindow());

    // ScrollWindow() must be called after updating the scroll position, so
    // that it can be used, e.g. to convert between logical and device
    // coordinates, in the overridden version of this function.
    win->Scroll(0, 3);

    REQUIRE( win->GetScrollWindowCallCount() == 1 );
    CHECK( win->GetLastScrollWindowDelta() == wxPoint(0, -30) );
    CHECK( win->GetLastScrollWindowViewStart() == wxPoint(0, 3) );

    win->ResetScrollWindowCalls();
    win->Scroll(2, -1);

    REQUIRE( win->GetScrollWindowCallCount() == 1 );
    CHECK( win->GetLastScrollWindowDelta() == wxPoint(-20, 0) );
    CHECK( win->GetLastScrollWindowViewStart() == wxPoint(2, 3) );

    // When scrolling in both directions, ScrollWindow() is called twice and
    // the view start must be fully updated by the time of the last call.
    win->ResetScrollWindowCalls();
    win->Scroll(1, 1);

    REQUIRE( win->GetScrollWindowCallCount() == 2 );
    CHECK( win->GetLastScrollWindowViewStart() == wxPoint(1, 1) );
}

// Shrinking the virtual size of a window scrolled near its end must move the
// scrollbar's position back into the new range: a position past the end puts
// the thumb outside the trough, where it is not drawn at all.
TEST_CASE_METHOD(WindowTestCase,
                 "Window::ScrolledWindowShrinkKeepsThumbInRange",
                 "[window][scroll]")
{
    auto win = make_unique<wxScrolledWindow>(wxTheApp->GetTopWindow(),
                                             wxID_ANY, wxDefaultPosition,
                                             wxSize(100, 100));
    win->SetScrollbars(10, 10, 10, 100);

    // Scroll as far down as the window goes. How the ports report the range
    // differs (wxQt subtracts the thumb), so the end positions are measured
    // by scrolling there rather than computed.
    win->Scroll(0, 100);
    const int oldEnd = win->GetViewStart().y;
    REQUIRE( oldEnd > 0 );

    // Still taller than the window, so that the scrollbar keeps its thumb,
    // but short enough for the old position to be past the end.
    win->SetVirtualSize(100, 300);
    const int posAfterShrink = win->GetScrollPos(wxVERTICAL);
    const int startAfterShrink = win->GetViewStart().y;

    win->Scroll(0, 100);
    const int newEnd = win->GetViewStart().y;
    REQUIRE( newEnd > 0 );
    REQUIRE( newEnd < oldEnd );

    CHECK( posAfterShrink == win->GetScrollPos(wxVERTICAL) );
    CHECK( startAfterShrink == newEnd );
}

#endif // wxUSE_SCROLLBAR

TEST_CASE_METHOD(WindowTestCase, "Window::ShowHideEvent", "[window]")
{
    SECTION("Normal window")
    {
        DoTestShowHideEvent(m_window);
    }

    SECTION("Frozen window")
    {
        wxWindowUpdateLocker freeze(m_window->GetParent() );
        REQUIRE( m_window->IsFrozen() );

        DoTestShowHideEvent(m_window);
    }
}

TEST_CASE_METHOD(WindowTestCase, "Window::KeyEvent", "[window]")
{
#if wxUSE_UIACTIONSIMULATOR
    if ( !EnableUITests() )
        return;

    EventCounter keydown(m_window, wxEVT_KEY_DOWN);
    EventCounter keyup(m_window, wxEVT_KEY_UP);
    EventCounter keychar(m_window, wxEVT_CHAR);

    wxUIActionSimulator sim;

    m_window->SetFocus();
    wxYield();

    sim.Text("text");
    sim.Char(WXK_SHIFT);
    wxYield();

    CHECK( keydown.GetCount() == 5 );
    CHECK( keyup.GetCount() == 5 );
    CHECK( keychar.GetCount() == 4 );
#endif
}

TEST_CASE_METHOD(WindowTestCase, "Window::MouseWheel", "[window]")
{
#if wxUSE_UIACTIONSIMULATOR
    if ( !EnableUITests() )
        return;

    struct WheelInfo
    {
        wxMouseWheelAxis axis;
        int rotation;
    };
    std::vector<WheelInfo> wheels;

    m_window->Bind(wxEVT_MOUSEWHEEL, [&wheels](wxMouseEvent& event)
        {
            wheels.push_back({event.GetWheelAxis(), event.GetWheelRotation()});
        });

    wxUIActionSimulator sim;

    // Before Windows 10, wheel events were sent to the focused window rather
    // than the one under the mouse, so make sure our window has focus.
    m_window->SetFocus();

    const wxRect rect = m_window->GetScreenRect();
    sim.MouseMove(rect.GetPosition() + rect.GetSize() / 2);
    wxYield();

    int rotation = 0;
    wxMouseWheelAxis axis = wxMOUSE_WHEEL_VERTICAL;

    SECTION("Up")
    {
        rotation = 1;
    }

    SECTION("Down")
    {
        rotation = -2;
    }

    SECTION("Right")
    {
        rotation = 1;
        axis = wxMOUSE_WHEEL_HORIZONTAL;
    }

    SECTION("Left")
    {
        rotation = -2;
        axis = wxMOUSE_WHEEL_HORIZONTAL;
    }

    REQUIRE( sim.MouseWheel(rotation, axis) );

    WaitFor("mouse wheel event", [&wheels]() { return !wheels.empty(); });

    // We may get more than one event for a multi-notch rotation, so wait a bit
    // more to let all of them arrive.
    YieldForAWhile();

    REQUIRE( !wheels.empty() );

    // Don't check the exact rotation value as it depends on the platform and
    // possibly the user settings, but its sign must be correct.
    int total = 0;
    for ( const auto& wheel : wheels )
    {
        CHECK( wheel.axis == axis );
        total += wheel.rotation;
    }

    if ( rotation > 0 )
        CHECK( total > 0 );
    else
        CHECK( total < 0 );
#endif // wxUSE_UIACTIONSIMULATOR
}

TEST_CASE_METHOD(WindowTestCase, "Window::FocusEvent", "[window]")
{
#ifndef __WXOSX__
    if ( IsAutomaticTest() )
    {
        // Skip this test when running under buildbot, it fails there for
        // unknown reason and this failure can't be reproduced locally.
        return;
    }

    EventCounter setfocus(m_window, wxEVT_SET_FOCUS);
    EventCounter killfocus(m_window, wxEVT_KILL_FOCUS);

    m_window->SetFocus();

    CHECK(setfocus.WaitEvent(500));
    CHECK_FOCUS_IS( m_window );

    wxButton* button = new wxButton(wxTheApp->GetTopWindow(), wxID_ANY);

    button->SetFocus();
    wxYield();

    CHECK( killfocus.GetCount() == 1 );
    CHECK(!m_window->HasFocus());
#endif
}

// Hiding a frame must not take the focus from a window in another one.
//
// This is GTK-only: under macOS the focus follows the key window, so showing
// the other frame takes it there and SetFocus() in the main frame, which is
// not key, leaves FindFocus() pointing into the other one.
#ifdef __WXGTK__
TEST_CASE_METHOD(WindowTestCase, "Window::FocusKeptWhenOtherFrameHidden",
                 "[window][focus]")
{
    // Hiding a frame clears its focus widget, which needs the frame to have
    // been shown and to contain something focusable, as wxLogWindow does.
    std::unique_ptr<wxFrame> other(new wxFrame(nullptr, wxID_ANY, "Other"));
    new wxTextCtrl(other.get(), wxID_ANY);
    other->Show();
    YieldForAWhile();

    EventCounter setfocus(m_window, wxEVT_SET_FOCUS);
    EventCounter killfocus(m_window, wxEVT_KILL_FOCUS);

    m_window->SetFocus();
    if ( !setfocus.WaitEvent(500) )
    {
        // Without focus there is nothing this test could see being lost.
        WARN("Couldn't set focus, skipping test.");
        return;
    }
    CHECK_FOCUS_IS( m_window );

    other->Show(false);
    YieldForAWhile();

    CHECK( killfocus.GetCount() == 0 );
    CHECK_FOCUS_IS( m_window );
}
#endif // __WXGTK__

TEST_CASE_METHOD(WindowTestCase, "Window::Mouse", "[window]")
{
    wxCursor cursor(wxCURSOR_HAND);
    m_window->SetCursor(cursor);

    CHECK(m_window->GetCursor().IsOk());

#if wxUSE_CARET
    CHECK(!m_window->GetCaret());

    wxCaret* caret = nullptr;

    // Try creating the caret in two different, but normally equivalent, ways.
    SECTION("Caret 1-step")
    {
        caret = new wxCaret(m_window, 16, 16);
    }

    SECTION("Caret 2-step")
    {
        caret = new wxCaret();
        caret->Create(m_window, 16, 16);
    }

    m_window->SetCaret(caret);

    CHECK(m_window->GetCaret()->IsOk());
#endif

    m_window->CaptureMouse();

    CHECK(m_window->HasCapture());

    m_window->ReleaseMouse();

    CHECK(!m_window->HasCapture());
}

#if wxUSE_UIACTIONSIMULATOR
// wxAuiToolBar repaints its pressed button with Update() before capturing the
// mouse in its wxEVT_LEFT_DOWN handler, and gives the capture back in its
// wxEVT_LEFT_UP handler only if it holds it. A button release delivered while
// the down handler is still running finds no capture to give back, and the one
// taken afterwards then sends every later click, including those on any sash,
// to this window.
TEST_CASE_METHOD(WindowTestCase, "Window::ReleaseAfterLeftDownHandler",
                 "[window][mouse]")
{
    if ( !EnableUITests() )
        return;

    m_window->SetSize(wxSize(200, 200));
    m_window->Refresh();
    m_window->Update();

    bool inDown = false;
    bool releasedDuringDown = false;
    int upsDuringDown = 0;
    int ups = 0;
    bool upHadCapture = false;

    m_window->Bind(wxEVT_LEFT_DOWN, [&](wxMouseEvent&)
    {
        inDown = true;
        m_window->Refresh();
        m_window->Update();
        // Whether the release had already arrived by now: only then does this
        // test say anything about where it was delivered.
        releasedDuringDown = !wxGetMouseState().LeftIsDown();
        m_window->CaptureMouse();
        inDown = false;
    });
    m_window->Bind(wxEVT_LEFT_UP, [&](wxMouseEvent&)
    {
        ++ups;
        if ( inDown )
            ++upsDuringDown;
        upHadCapture = m_window->HasCapture();
        if ( m_window->HasCapture() )
            m_window->ReleaseMouse();
    });

    wxUIActionSimulator sim;
    sim.MouseMove(m_window->ClientToScreen(wxPoint(100, 100)));
    wxYield();
    sim.MouseClick();

    WaitFor("the button release", [&]() { return ups > 0; });

    // A capture left behind would break every later test using the mouse.
    while ( m_window->HasCapture() )
        m_window->ReleaseMouse();

    if ( !releasedDuringDown )
    {
        WARN("The release came after the wxEVT_LEFT_DOWN handler; "
             "nothing to check.");
        return;
    }

    CHECK( ups == 1 );
    CHECK( upsDuringDown == 0 );
    CHECK( upHadCapture );
}

TEST_CASE_METHOD(WindowTestCase, "Window::PressAfterLayoutChange",
                 "[window][mouse]")
{
    if ( !EnableUITests() )
        return;

    m_window->SetSize(wxSize(200, 100));

    wxWindow* const left =
        new wxWindow(m_window, wxID_ANY, wxPoint(0, 0), wxSize(150, 100));
    wxWindow* const right =
        new wxWindow(m_window, wxID_ANY, wxPoint(150, 0), wxSize(50, 100));

    int leftMotions = 0;
    int leftDowns = 0;
    int rightDowns = 0;
    int ups = 0;
    left->Bind(wxEVT_MOTION, [&](wxMouseEvent&) { ++leftMotions; });
    left->Bind(wxEVT_LEFT_DOWN, [&](wxMouseEvent&) { ++leftDowns; });
    right->Bind(wxEVT_LEFT_DOWN, [&](wxMouseEvent&) { ++rightDowns; });
    left->Bind(wxEVT_LEFT_UP, [&](wxMouseEvent&) { ++ups; });
    right->Bind(wxEVT_LEFT_UP, [&](wxMouseEvent&) { ++ups; });

    m_window->Refresh();
    m_window->Update();

    wxUIActionSimulator sim;
    sim.MouseMove(m_window->ClientToScreen(wxPoint(120, 50)));

    // Without this, the click below would not be a press over a window that
    // has moved away, whatever window got it.
    WaitFor("the pointer over the left window",
            [&]() { return leftMotions > 0; });
    REQUIRE( leftMotions > 0 );

    // Move the boundary to the left of the pointer, which does not move.
    // Painting comes after layout, so a paint at the new size shows that the
    // move has really happened.
    bool rightRepainted = false;
    right->Bind(wxEVT_PAINT, [&](wxPaintEvent&)
    {
        wxPaintDC dc(right);
        if ( right->GetClientSize().x == 100 )
            rightRepainted = true;
    });

    left->SetSize(100, 100);
    right->SetSize(100, 0, 100, 100);
    right->Refresh();

    WaitFor("the new layout", [&]() { return rightRepainted; });

    sim.MouseClick();

    WaitFor("the button release", [&]() { return ups > 0; });

    CHECK( rightDowns == 1 );
    CHECK( leftDowns == 0 );
}

// Not under MSW, where the press on the thumb starts the system's modal
// scrollbar tracking loop inside the next wxYield(). Only the release ends
// that loop, and this test sends it after the yield returns.
#if wxUSE_SCROLLBAR && !defined(__WXMSW__)
TEST_CASE_METHOD(WindowTestCase, "Window::PressAfterScrollbarClick",
                 "[window][mouse]")
{
    if ( !EnableUITests() )
        return;

    m_window->SetSize(wxSize(200, 100));

    wxScrolledWindow* const scrolled =
        new wxScrolledWindow(m_window, wxID_ANY,
                             wxPoint(0, 0), wxSize(150, 100),
                             wxVSCROLL | wxALWAYS_SHOW_SB);
    scrolled->SetScrollRate(0, 10);
    scrolled->SetVirtualSize(150, 1000);

    wxWindow* const other =
        new wxWindow(m_window, wxID_ANY, wxPoint(150, 0), wxSize(50, 100));

    int otherDowns = 0;
    int otherUps = 0;
    other->Bind(wxEVT_LEFT_DOWN, [&](wxMouseEvent&) { ++otherDowns; });
    other->Bind(wxEVT_LEFT_UP, [&](wxMouseEvent&) { ++otherUps; });

    m_window->Refresh();
    m_window->Update();
    wxYield();

    // Drag the thumb of the scrollbar at the right edge downwards.
    wxUIActionSimulator sim;
    sim.MouseMove(scrolled->ClientToScreen(wxPoint(146, 5)));
    wxYield();
    sim.MouseDown();
    wxYield();
    for ( int y = 6; y < 60; y += 4 )
    {
        sim.MouseMove(scrolled->ClientToScreen(wxPoint(146, y)));
        wxYield();
    }

    // Without the view actually scrolling, the click below would not follow
    // a scrollbar drag at all.
    WaitFor("the scrollbar to scroll",
            [&]() { return scrolled->GetViewStart().y > 0; });
    if ( scrolled->GetViewStart().y == 0 )
    {
        // A button left down would break every later test using the mouse.
        sim.MouseUp();
        wxYield();

#ifdef __WXGTK3__
        FAIL("Dragging the scrollbar thumb did not scroll.");
#else
        // Other ports, and GTK 2 with its stepper arrows, may put the thumb
        // somewhere else.
        WARN("Dragging the scrollbar thumb did not scroll; nothing to check.");
        return;
#endif
    }

    SECTION("Released over the scrollbar")
    {
    }

    SECTION("Scrollbar hidden while held")
    {
        // The scrollbar never sees this release, as happens for reasons not
        // yet known under KDE Wayland.
        scrolled->Hide();
        wxYield();
    }

    sim.MouseUp();
    wxYield();

    sim.MouseMove(other->ClientToScreen(wxPoint(25, 50)));
    wxYield();
    sim.MouseClick();

    WaitFor("the press on the other window",
            [&]() { return otherUps > 0; });

    CHECK( otherDowns == 1 );
    CHECK( otherUps == 1 );
}
#endif // wxUSE_SCROLLBAR && !__WXMSW__
#endif // wxUSE_UIACTIONSIMULATOR

#ifdef __WXGTK4__
TEST_CASE_METHOD(WindowTestCase, "Window::DestroyOverlayRemovesNativeChild",
                 "[window][overlay]")
{
    m_window->SetSize(200, 150);
    m_window->Show();
    wxYield();

    wxPizza* const pizza = WX_PIZZA(m_window->GetConnectWidget());
    const unsigned int initialChildCount = g_list_length(pizza->m_children);

    unsigned int state = 0x28;
    for (int i = 0; i < 32; ++i)
    {
        state = state * 1664525u + 1013904223u;
        m_window->SetSize(100 + state % 200, 100 + (state >> 16) % 150);

        {
            wxOverlay overlay;
            wxClientDC dc(m_window);
            {
                wxDCOverlay overlayDC(overlay, &dc);
            }

            REQUIRE( g_list_length(pizza->m_children) == initialChildCount + 1 );
        }

        CHECK( g_list_length(pizza->m_children) == initialChildCount );
    }
}

TEST_CASE_METHOD(WindowTestCase, "Window::MoveVisibleCaret",
                 "[window][caret]")
{
    class BlinkTimeRestorer
    {
    public:
        BlinkTimeRestorer()
            : m_blinkTime(wxCaret::GetBlinkTime())
        {
            wxCaret::SetBlinkTime(0);
        }

        ~BlinkTimeRestorer()
        {
            wxCaret::SetBlinkTime(m_blinkTime);
        }

    private:
        const int m_blinkTime;
    } restoreBlinkTime;

    constexpr int windowWidth = 200;
    constexpr int windowHeight = 150;
    constexpr int caretWidth = 3;
    constexpr int caretHeight = 12;

    m_window->SetSize(windowWidth, windowHeight);
    m_window->Show();
    wxYield();

    wxCaret* const caret = new wxCaret(m_window, caretWidth, caretHeight);
    m_window->SetCaret(caret);

    const wxPoint initialPosition(7, 9);
    caret->Move(initialPosition);
    caret->Show();
    wxYield();

    GtkWidget* overlay = nullptr;
    GtkWidget* const connectWidget = m_window->GetConnectWidget();
    for (GtkWidget* child = gtk_widget_get_first_child(connectWidget);
         child;
         child = gtk_widget_get_next_sibling(child))
    {
        if (GTK_IS_DRAWING_AREA(child) && !gtk_widget_get_can_target(child))
        {
            overlay = child;
            break;
        }
    }
    REQUIRE( overlay );

    const auto getOverlayPosition = [overlay]
    {
        graphene_rect_t bounds;
        REQUIRE( gtk_widget_compute_bounds(overlay,
                                            gtk_widget_get_parent(overlay),
                                            &bounds) );
        return wxPoint(wxRound(bounds.origin.x), wxRound(bounds.origin.y));
    };

    CHECK( getOverlayPosition() == initialPosition );

    const wxPoint positions[] =
    {
        wxPoint(31, 17),
        wxPoint(0, 0),
        wxPoint(177, 133),
        wxPoint(83, 61)
    };
    for (const wxPoint& position : positions)
    {
        caret->Move(position);
        wxYield();
        CHECK( getOverlayPosition() == position );
    }

    // Exercise the same position invariant over a wider deterministic sample
    // without allowing the caret to extend beyond the window.
    unsigned state = 0x71;
    for (int i = 0; i < 32; ++i)
    {
        state = state * 1664525u + 1013904223u;
        const wxPoint position(
            state % (windowWidth - caretWidth + 1),
            (state >> 16) % (windowHeight - caretHeight + 1));
        caret->Move(position);
        wxYield();
        CHECK( getOverlayPosition() == position );
    }

    caret->OnTimer();
    const wxPoint blinkedOutMovePosition(47, 29);
    caret->Move(blinkedOutMovePosition);
    wxYield();
    caret->OnTimer();
    wxYield();
    CHECK( getOverlayPosition() == blinkedOutMovePosition );

    caret->Hide();
    const wxPoint hiddenMovePosition(19, 23);
    caret->Move(hiddenMovePosition);
    wxYield();
    caret->Show();
    wxYield();
    CHECK( getOverlayPosition() == hiddenMovePosition );
}

// GSK keeps what a window paints as a cairo recording and, when only a part of
// the window has changed, replays it onto just that part. A paint handler
// clipping to a region of several rectangles -- wxGrid does, around merged
// cells -- made that replay crash inside cairo when the part lay between the
// rectangles.
TEST_CASE("Window::RegionClipReplaysBetweenRects", "[window][paint]")
{
    const int w = 200;
    const int h = 100;
    std::unique_ptr<wxWindow> const win(
        new wxWindow(wxTheApp->GetTopWindow(), wxID_ANY,
                     wxDefaultPosition, wxSize(w, h)));
    win->Bind(wxEVT_PAINT, [&](wxPaintEvent&)
    {
        wxPaintDC dc(win.get());
        wxRegion region(0, 0, 50, h);
        region.Union(w - 50, 0, 50, h);
        dc.SetDeviceClippingRegion(region);
        dc.SetBrush(*wxRED_BRUSH);
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.DrawRectangle(0, 0, w, h);
    });
    win->Show();
    wxYield();

    wxPizza* const pizza = WX_PIZZA(win->GetConnectWidget());
    GtkSnapshot* const snapshot = gtk_snapshot_new();
    pizza->snapshot_content(win.get(), snapshot, w, h);
    GskRenderNode* const node = gtk_snapshot_free_to_node(snapshot);
    REQUIRE( node );

    // Draws the node onto an image of the given part of the window, as GSK
    // does, and returns how many of its pixels were painted.
    const auto replay = [node](int x, int y, int rw, int rh)
    {
        cairo_surface_t* const image =
            cairo_image_surface_create(CAIRO_FORMAT_ARGB32, rw, rh);
        cairo_t* const cr = cairo_create(image);
        cairo_translate(cr, -x, -y);
        gsk_render_node_draw(node, cr);
        cairo_destroy(cr);
        cairo_surface_flush(image);

        const unsigned char* const data = cairo_image_surface_get_data(image);
        const int stride = cairo_image_surface_get_stride(image);
        int painted = 0;
        for ( int row = 0; row < rh; ++row )
        {
            const wxUint32* const pixels =
                reinterpret_cast<const wxUint32*>(data + row * stride);
            for ( int col = 0; col < rw; ++col )
            {
                if ( pixels[col] >> 24 )
                    ++painted;
            }
        }

        cairo_surface_destroy(image);
        return painted;
    };

    // The control: the handler really painted, and only inside the region.
    CHECK( replay(0, 0, w, h) == 2 * 50 * h );

    // This is what used to crash.
    CHECK( replay(w / 2 - 10, h / 2 - 10, 20, 20) == 0 );

    gsk_render_node_unref(node);
}

// GSK keeps what a window paints as a cairo recording and, when only a part of
// the window has changed, replays it onto just that part. Replaying a border
// recorded under a ring-shaped clip onto a part of the interior crashed inside
// cairo, which is what clicking into a text control in a file dialog did.
TEST_CASE("Window::BorderReplaysOntoInterior", "[window][paint]")
{
    const int w = 200;
    const int h = 100;
    std::unique_ptr<wxWindow> const win(
        new wxWindow(wxTheApp->GetTopWindow(), wxID_ANY,
                     wxDefaultPosition, wxSize(w, h), wxBORDER_SUNKEN));
    win->Show();
    wxYield();

    const cairo_rectangle_t extents = { 0, 0, double(w), double(h) };
    cairo_surface_t* const recording =
        cairo_recording_surface_create(CAIRO_CONTENT_COLOR_ALPHA, &extents);
    cairo_t* cr = cairo_create(recording);
    win->GTKDrawBorder(cr);
    cairo_destroy(cr);

    // Replays the recording onto an image of the given part of the window and
    // returns how many of its pixels were painted.
    const auto replay = [recording](int x, int y, int rw, int rh)
    {
        cairo_surface_t* const image =
            cairo_image_surface_create(CAIRO_FORMAT_ARGB32, rw, rh);
        cairo_t* const crImage = cairo_create(image);
        cairo_set_source_surface(crImage, recording, -x, -y);
        cairo_paint(crImage);
        cairo_destroy(crImage);
        cairo_surface_flush(image);

        const unsigned char* const data = cairo_image_surface_get_data(image);
        const int stride = cairo_image_surface_get_stride(image);
        int painted = 0;
        for ( int row = 0; row < rh; ++row )
        {
            const wxUint32* const pixels =
                reinterpret_cast<const wxUint32*>(data + row * stride);
            for ( int col = 0; col < rw; ++col )
            {
                if ( pixels[col] >> 24 )
                    ++painted;
            }
        }

        cairo_surface_destroy(image);
        return painted;
    };

    // The control: the border was really drawn, and only around the edge, so
    // that the part of the interior replayed below has nothing in it.
    const int ring = replay(0, 0, w, h);
    INFO("Painted pixels in the whole window: " << ring);
    CHECK( ring > 0 );
    CHECK( ring < w * h / 4 );

    // This is what used to crash.
    CHECK( replay(w / 2 - 10, h / 2 - 10, 20, 20) == 0 );

    cairo_surface_destroy(recording);
}

// Returns how many of the widget's scroll controllers would start a kinetic
// glide when a touchpad gesture ends, and how many scroll controllers it has.
static void
CountKineticScrollControllers(GtkWidget* widget, int* kinetic, int* total)
{
    *kinetic = *total = 0;

    GListModel* const controllers = gtk_widget_observe_controllers(widget);
    const guint count = g_list_model_get_n_items(controllers);
    for ( guint n = 0; n < count; n++ )
    {
        GObject* const c = G_OBJECT(g_list_model_get_item(controllers, n));
        if ( GTK_IS_EVENT_CONTROLLER_SCROLL(c) )
        {
            ++*total;
            if ( gtk_event_controller_scroll_get_flags(
                        GTK_EVENT_CONTROLLER_SCROLL(c)) &
                    GTK_EVENT_CONTROLLER_SCROLL_KINETIC )
                ++*kinetic;
        }
        g_object_unref(c);
    }
    g_object_unref(controllers);
}

// A window handles wheel events itself, and when its handler scrolls
// something else -- wxMaxima scrolls a selected matrix -- the window must not
// move. GtkScrolledWindow records every touchpad scroll in a capture-phase
// controller, before wx sees it, and glides its own adjustments when the
// finger lifts, so the window jumped at the end of every such gesture.
//
// Injecting a touchpad gesture needs a Wayland compositor that can fake one,
// docs/gtk/probes/touchpad-scroll-end.cpp does that under sway; this checks
// the controllers that would act on it.
TEST_CASE_METHOD(WindowTestCase, "Window::ScrolledWindowNoKineticGlide",
                 "[window][scroll]")
{
    int kinetic, total;

    // The control: a plain GtkScrolledWindow does glide, so the walk below
    // finds the controllers it is looking for.
    GtkWidget* const native = gtk_scrolled_window_new();
    g_object_ref_sink(native);
    CountKineticScrollControllers(native, &kinetic, &total);
    g_object_unref(native);
    REQUIRE( total > 0 );
    REQUIRE( kinetic > 0 );

    std::unique_ptr<wxScrolledWindow> const win(
        new wxScrolledWindow(wxTheApp->GetTopWindow(), wxID_ANY));
    REQUIRE( GTK_IS_SCROLLED_WINDOW(win->GetHandle()) );

    CountKineticScrollControllers(win->GetHandle(), &kinetic, &total);
    CHECK( total > 0 );
    CHECK( kinetic == 0 );
}
#endif // __WXGTK4__

#if wxUSE_HELP
TEST_CASE_METHOD(WindowTestCase, "Window::ContextHelpCaptureLost",
                 "[window][help]")
{
#ifdef __WXOSX__
    if ( IsAutomaticTest() )
    {
        // For some not well-understood reason this test results in failures in
        // another test run later in the CI: somehow executing it makes the
        // child outside of the refreshed rectangle still be repainted there.
        WARN("Skipping the test result in Window::Refresh test failures later.");
        return;
    }
#endif // __WXOSX__

    auto const winPtr =
        make_unique<ContextHelpCaptureLostTester>(wxTheApp->GetTopWindow());
    auto* const win = winPtr.get();

    ContextHelpTester contextHelp(win);

    ContextHelpCaptureLostState state(win, contextHelp);
    state.Start();

    CHECK(contextHelp.BeginContextHelp(win));

    state.Done();
    CHECK(state.WasCaptureLostSent());
    CHECK(!state.WasFallbackUsed());
    CHECK(!win->HasCapture());
}
#endif // wxUSE_HELP

TEST_CASE_METHOD(WindowTestCase, "Window::Properties", "[window]")
{
    m_window->SetLabel("label");

    CHECK( m_window->GetLabel() == "label" );

    m_window->SetName("name");

    CHECK( m_window->GetName() == "name" );

    //As we used wxID_ANY we should have a negative id
    CHECK(m_window->GetId() < 0);

    m_window->SetId(wxID_HIGHEST + 10);

    CHECK( m_window->GetId() == wxID_HIGHEST + 10 );
}

#ifdef __WXGTK4__
TEST_CASE_METHOD(WindowTestCase, "Window::TransparentBackgroundSupport",
                 "[window][transparent]")
{
    wxString reason;
    CHECK( m_window->IsTransparentBackgroundSupported(&reason) );
}

TEST_CASE_METHOD(WindowTestCase, "Window::TransientPopupClientSize",
                 "[window][popup][scroll]")
{
    wxWindow* const parent = wxTheApp->GetTopWindow();
    wxPopupTransientWindow popup(parent);
    new wxScrolledWindow(&popup, wxID_ANY, wxDefaultPosition,
                         wxSize(300, 300));
    popup.SetClientSize(300, 300);
    popup.Position(parent->ClientToScreen(wxPoint(20, 20)), wxSize(1, 1));

    popup.Popup();
    wxYield();

    GtkWidget* const content =
        gtk_popover_get_child(GTK_POPOVER(popup.GetHandle()));
    CHECK( gtk_widget_get_width(content) == 300 );
    CHECK( gtk_widget_get_height(content) == 300 );

    popup.Dismiss();
}
TEST_CASE_METHOD(WindowTestCase, "Window::PopupPosition", "[window][popup]")
{
    m_window->SetSize(300, 300);

    long style = wxBORDER_NONE;
    wxLayoutDirection dir = wxLayout_LeftToRight;
    SECTION("No border") { }
    SECTION("Border") { style = wxBORDER_SUNKEN; }
    SECTION("RTL")
    {
        dir = wxLayout_RightToLeft;
        style = wxBORDER_SUNKEN;
    }

    wxWindow* const parent =
        new wxWindow(m_window, wxID_ANY, wxPoint(10, 10), wxSize(280, 280),
                     style);
    parent->SetLayoutDirection(dir);
    YieldForAWhile();

    // The left edge of a window is where its last pixel is in RTL.
    const auto leftOf = [](wxWindow* win)
    {
        const int width = win->GetClientSize().x;
        return win->GetLayoutDirection() == wxLayout_RightToLeft
                ? win->ClientToScreen(wxPoint(width, 0))
                : win->ClientToScreen(wxPoint(0, 0));
    };

    // A child has the same position whatever its own layout direction is.
    CHECK( leftOf(parent).x - leftOf(m_window).x <= 12 );

    wxPopupWindow popup(parent);
    popup.SetSize(80, 60);

    const wxPoint pos = m_window->ClientToScreen(wxPoint(60, 40));
    popup.Move(pos);

    // Known before it is shown...
    CHECK( leftOf(&popup) == pos );

    popup.Show();
    REQUIRE( WaitFor("popup", [&]()
        { return gtk_widget_get_mapped(popup.GetHandle()) != 0; }) );
    YieldForAWhile();

    // ... and the same as where it really is after it. The vertical position
    // depends on the decorations of the theme and is not exact.
    CHECK( leftOf(&popup).x == pos.x );
    CHECK( std::abs(leftOf(&popup).y - pos.y) <= 2 );
    CHECK( popup.ScreenToClient(popup.ClientToScreen(wxPoint(7, 9)))
            == wxPoint(7, 9) );

    popup.Hide();
}

#if wxUSE_UIACTIONSIMULATOR

TEST_CASE_METHOD(WindowTestCase, "Window::WarpPointer", "[window][mouse]")
{
    // Only possible with X11.
    if ( !EnableUITests() || IsRunningUnderWayland() )
        return;

    m_window->SetSize(300, 200);
    YieldForAWhile();

    m_window->WarpPointer(20, 30);
    CHECK( wxGetMousePosition() == m_window->ClientToScreen(wxPoint(20, 30)) );

    m_window->WarpPointer(50, 60);
    CHECK( wxGetMousePosition() == m_window->ClientToScreen(wxPoint(50, 60)) );
}

TEST_CASE_METHOD(WindowTestCase, "Window::CaptureByAnotherWindow",
                 "[window][mouse]")
{
    if ( !EnableUITests() )
        return;

    m_window->SetSize(300, 200);
    wxWindow* const pressed =
        new wxWindow(m_window, wxID_ANY, wxPoint(10, 10), wxSize(50, 50));
    wxWindow* const capturing =
        new wxWindow(m_window, wxID_ANY, wxPoint(100, 10), wxSize(50, 50));

    // As done by code starting to drag something in a window created for it.
    pressed->Bind(wxEVT_LEFT_DOWN,
                  [&](wxMouseEvent&) { capturing->CaptureMouse(); });
    capturing->Bind(wxEVT_LEFT_UP,
                    [&](wxMouseEvent&) { capturing->ReleaseMouse(); });

    int motionPressed = 0;
    pressed->Bind(wxEVT_MOTION, [&](wxMouseEvent&) { motionPressed++; });

    int motionCapturing = 0;
    wxPoint last;
    capturing->Bind(wxEVT_MOTION, [&](wxMouseEvent& event)
    {
        motionCapturing++;
        last = event.GetPosition();
    });

    YieldForAWhile();

    wxUIActionSimulator sim;
    sim.MouseMove(pressed->ClientToScreen(wxPoint(5, 5)));
    YieldForAWhile();
    sim.MouseDown();
    REQUIRE( WaitFor("capture", [&]() { return capturing->HasCapture(); }) );

    motionPressed = 0;
    motionCapturing = 0;
    sim.MouseMove(capturing->ClientToScreen(wxPoint(20, 25)));
    CHECK( WaitFor("motion", [&]() { return motionCapturing > 0; }) );
    YieldForAWhile();

    CHECK( motionPressed == 0 );
    CHECK( last == wxPoint(20, 25) );

    sim.MouseUp();
    CHECK( WaitFor("release", [&]() { return !capturing->HasCapture(); }) );
}

#endif // wxUSE_UIACTIONSIMULATOR

#if wxUSE_UIACTIONSIMULATOR

// The native controls use some of the keys themselves, but the program must
// have the chance to handle them first.
TEST_CASE("Window::NativeControlKeyEvents", "[window][keyboard]")
{
    if ( !EnableUITests() )
        return;

    wxWindow* const parent = wxTheApp->GetTopWindow();

    wxArrayString items;
    for ( int n = 0; n < 5; ++n )
        items.push_back(wxString::Format("item %d", n));

    const wxSize size(150, wxDefaultCoord);
    std::unique_ptr<wxWindow> win;
    SECTION("wxListBox")
    {
        win.reset(new wxListBox(parent, wxID_ANY, wxDefaultPosition,
                                wxSize(150, 100), items));
    }
    SECTION("wxChoice")
    {
        win.reset(new wxChoice(parent, wxID_ANY, wxDefaultPosition,
                               size, items));
    }
    SECTION("wxSlider")
    {
        win.reset(new wxSlider(parent, wxID_ANY, 5, 0, 10, wxDefaultPosition,
                               size));
    }
    SECTION("wxSlider with labels")
    {
        win.reset(new wxSlider(parent, wxID_ANY, 5, 0, 10, wxDefaultPosition,
                               size, wxSL_LABELS));
    }

    wxVector<int> keys;
    win->Bind(wxEVT_KEY_DOWN, [&](wxKeyEvent& event)
    {
        keys.push_back(event.GetKeyCode());

        // This one is handled here and must not do anything else.
        if ( event.GetKeyCode() != WXK_SPACE )
            event.Skip();
    });

    win->SetFocus();
    YieldForAWhile();

    wxUIActionSimulator sim;
    const int expected[] = { WXK_DOWN, WXK_HOME, WXK_SPACE, 'B' };
    for ( int key : expected )
    {
        sim.Char(key);
        YieldForAWhile();
    }

    REQUIRE( keys.size() == WXSIZEOF(expected) );
    for ( size_t n = 0; n < keys.size(); ++n )
        CHECK( keys[n] == expected[n] );
}

TEST_CASE("Window::EscapeInChoicePopup", "[window][keyboard]")
{
    if ( !EnableUITests() )
        return;

    wxWindow* const parent = wxTheApp->GetTopWindow();
    auto choice = make_unique<wxChoice>(parent, wxID_ANY);
    choice->Append("one");
    choice->Append("two");

    // This is how a dialog finds out that it should be closed.
    int escapes = 0;
    choice->Bind(wxEVT_CHAR_HOOK, [&](wxKeyEvent& event)
    {
        if ( event.GetKeyCode() == WXK_ESCAPE )
            escapes++;
        event.Skip();
    });

    choice->SetFocus();
    YieldForAWhile();

    GtkWidget* const popover = GTK_WIDGET(
        gtk_menu_button_get_popover(GTK_MENU_BUTTON(choice->GetHandle())));

    wxUIActionSimulator sim;
    sim.Char(WXK_SPACE);
    REQUIRE( WaitFor("popup", [&]()
        { return gtk_widget_get_mapped(popover) != 0; }, 1000) );

    // This just closes the popup...
    sim.Char(WXK_ESCAPE);
    CHECK( WaitFor("popup closed", [&]()
        { return !gtk_widget_get_mapped(popover); }, 1000) );
    CHECK( escapes == 0 );

    // ... and only this is for the program.
    sim.Char(WXK_ESCAPE);
    CHECK( WaitFor("escape", [&]() { return escapes == 1; }) );
}

#endif // wxUSE_UIACTIONSIMULATOR

#endif // __WXGTK4__

#if wxUSE_TOOLTIPS
TEST_CASE_METHOD(WindowTestCase, "Window::ToolTip", "[window]")
{
    CHECK(!m_window->GetToolTip());
    CHECK( m_window->GetToolTipText() == "" );

    m_window->SetToolTip("text tip");

    CHECK( m_window->GetToolTipText() == "text tip" );

    m_window->UnsetToolTip();

    CHECK(!m_window->GetToolTip());
    CHECK( m_window->GetToolTipText() == "" );

    wxToolTip* tip = new wxToolTip("other tip");

    m_window->SetToolTip(tip);

    CHECK( m_window->GetToolTip() == tip );
    CHECK( m_window->GetToolTipText() == "other tip" );
}
#endif // wxUSE_TOOLTIPS

#if wxUSE_RICHTOOLTIP
TEST_CASE_METHOD(WindowTestCase, "Window::RichToolTip", "[window][richtooltip]")
{
    wxRichToolTip tip1("First title", "First message");
    tip1.SetTimeout(100);
    tip1.ShowFor(m_window);

    wxRichToolTip tip2("Second title", "Second message");
    tip2.SetTimeout(10);
    tip2.ShowFor(m_window);

    YieldForAWhile();

    SUCCEED();
}
#endif // wxUSE_RICHTOOLTIP

TEST_CASE_METHOD(WindowTestCase, "Window::Help", "[window]")
{
#if wxUSE_HELP
    wxHelpProvider::Set(new wxSimpleHelpProvider());

    CHECK( m_window->GetHelpText() == "" );

    m_window->SetHelpText("helptext");

    CHECK( m_window->GetHelpText() == "helptext" );
#endif
}

TEST_CASE_METHOD(WindowTestCase, "Window::Parent", "[window]")
{
    CHECK( m_window->GetGrandParent() == static_cast<wxWindow*>(nullptr) );
    CHECK( m_window->GetParent() == wxTheApp->GetTopWindow() );
}

TEST_CASE_METHOD(WindowTestCase, "Window::Siblings", "[window]")
{
    CHECK( m_window->GetNextSibling() == static_cast<wxWindow*>(nullptr) );
    CHECK( m_window->GetPrevSibling() == static_cast<wxWindow*>(nullptr) );

    wxWindow* newwin = new wxWindow(wxTheApp->GetTopWindow(), wxID_ANY);

    CHECK( m_window->GetNextSibling() == newwin );
    CHECK( m_window->GetPrevSibling() == static_cast<wxWindow*>(nullptr) );

    CHECK( newwin->GetNextSibling() == static_cast<wxWindow*>(nullptr) );
    CHECK( newwin->GetPrevSibling() == m_window );

    wxDELETE(newwin);
}

TEST_CASE_METHOD(WindowTestCase, "Window::Children", "[window]")
{
    CHECK( m_window->GetChildren().GetCount() == 0 );

    wxWindow* child1 = new wxWindow(m_window, wxID_ANY);

    CHECK( m_window->GetChildren().GetCount() == 1 );

    m_window->RemoveChild(child1);

    CHECK( m_window->GetChildren().GetCount() == 0 );

    child1->SetId(wxID_HIGHEST + 1);
    child1->SetName("child1");

    m_window->AddChild(child1);

    CHECK( m_window->GetChildren().GetCount() == 1 );
    CHECK( m_window->FindWindow(wxID_HIGHEST + 1) == child1 );
    CHECK( m_window->FindWindow("child1") == child1 );

    m_window->DestroyChildren();

    CHECK( m_window->GetChildren().GetCount() == 0 );
}

TEST_CASE_METHOD(WindowTestCase, "Window::Focus", "[window]")
{
#ifndef __WXOSX__
    CHECK(!m_window->HasFocus());

    if ( m_window->AcceptsFocus() )
    {
        m_window->SetFocus();
        CHECK_FOCUS_IS(m_window);
    }

    //Set the focus back to the main window
    wxTheApp->GetTopWindow()->SetFocus();

    if ( m_window->AcceptsFocusFromKeyboard() )
    {
        m_window->SetFocusFromKbd();
        CHECK_FOCUS_IS(m_window);
    }
#endif
}

TEST_CASE("Window::ContainerFocus", "[window][focus]")
{
    long style = wxTAB_TRAVERSAL;

    SECTION("Not scrollable") { }

    SECTION("Scrollable") { style |= wxVSCROLL; }

    auto panel = make_unique<wxPanel>(wxTheApp->GetTopWindow(), wxID_ANY,
                                      wxDefaultPosition, wxDefaultSize, style);
    const bool scrollable = (style & wxVSCROLL) != 0;

    // Windows without any children at all can still be focused, as they may
    // handle the keyboard input themselves.
    CHECK( panel->AcceptsFocus() );
    CHECK( panel->AcceptsFocusFromKeyboard() );

    new wxStaticText(panel.get(), wxID_ANY, "Label");

    // But TAB shouldn't stop on a window containing only children which can't
    // be focused, unless it can be scrolled from keyboard.
    CHECK( panel->AcceptsFocus() );
    CHECK( panel->AcceptsFocusFromKeyboard() == scrollable );

    // Unless explicitly requested.
    panel->EnableFocusFromKeyboard();
    CHECK( panel->AcceptsFocusFromKeyboard() );

    // Buttons don't accept focus from keyboard under macOS by default, so use
    // a control which always does.
    new wxTextCtrl(panel.get(), wxID_ANY);

    CHECK( panel->AcceptsFocusFromKeyboard() );
}

TEST_CASE("Window::NestedContainerFocus", "[window][focus]")
{
    auto outer = make_unique<wxPanel>(wxTheApp->GetTopWindow());
    auto inner = new wxPanel(outer.get());
    new wxStaticText(inner, wxID_ANY, "Label");

    // Neither the inner panel, containing only a label, nor the outer one,
    // containing only the inner panel, should be focusable from keyboard.
    CHECK( !inner->AcceptsFocusFromKeyboard() );
    CHECK( !outer->AcceptsFocusFromKeyboard() );

    // But both of them should become focusable as soon as there is something
    // focusable inside them.
    new wxTextCtrl(inner, wxID_ANY);

    CHECK( inner->AcceptsFocusFromKeyboard() );
    CHECK( outer->AcceptsFocusFromKeyboard() );
}

TEST_CASE_METHOD(WindowTestCase, "Window::Positioning", "[window]")
{
    //Some basic tests for consistency
    int x, y;
    m_window->GetPosition(&x, &y);

    CHECK( m_window->GetPosition().x == x );
    CHECK( m_window->GetPosition().y == y );
    CHECK( m_window->GetRect().GetTopLeft() == m_window->GetPosition() );

    m_window->GetScreenPosition(&x, &y);
    CHECK( m_window->GetScreenPosition().x == x );
    CHECK( m_window->GetScreenPosition().y == y );
    CHECK( m_window->GetScreenRect().GetTopLeft() == m_window->GetScreenPosition() );
}

TEST_CASE_METHOD(WindowTestCase, "Window::PositioningBeyondShortLimit", "[window]")
{
#ifdef __WXMSW__
    //Positioning under MSW is limited to short relative coordinates

    //
    //Test window creation beyond SHRT_MAX
    int commonDim = 10;
    wxWindow* w = new wxWindow(m_window, wxID_ANY,
                               wxPoint(0, SHRT_MAX + commonDim),
                               wxSize(commonDim, commonDim));
    CHECK( w->GetPosition().y == SHRT_MAX + commonDim );

    w->Move(0, 0);

    //
    //Test window moving beyond SHRT_MAX
    w->Move(0, SHRT_MAX + commonDim);
    CHECK( w->GetPosition().y == SHRT_MAX + commonDim );

    //
    //Test window moving below SHRT_MIN
    w->Move(0, SHRT_MIN - commonDim);
    CHECK( w->GetPosition().y == SHRT_MIN - commonDim );

    //
    //Test deferred move beyond SHRT_MAX
    m_window->SetVirtualSize(-1, SHRT_MAX + 2 * commonDim);
    wxWindow* bigWin = new wxWindow(m_window, wxID_ANY, wxDefaultPosition,
                                    //size is also limited by SHRT_MAX
                                    wxSize(commonDim, SHRT_MAX));
    wxSizer *sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(bigWin);
    sizer->AddSpacer(commonDim); //add some space to go beyond SHRT_MAX
    sizer->Add(w);
    m_window->SetSizer(sizer);
    m_window->Layout();
    CHECK( w->GetPosition().y == SHRT_MAX + commonDim );
#endif
}

TEST_CASE_METHOD(WindowTestCase, "Window::Show", "[window]")
{
    CHECK(m_window->IsShown());

    m_window->Hide();

    CHECK(!m_window->IsShown());

    m_window->Show();

    CHECK(m_window->IsShown());

    m_window->Show(false);

    CHECK(!m_window->IsShown());

    m_window->ShowWithEffect(wxSHOW_EFFECT_BLEND);

    CHECK(m_window->IsShown());

    m_window->HideWithEffect(wxSHOW_EFFECT_BLEND);

    CHECK(!m_window->IsShown());
}

TEST_CASE_METHOD(WindowTestCase, "Window::Enable", "[window]")
{
    CHECK(m_window->IsEnabled());

    m_window->Disable();

    CHECK(!m_window->IsEnabled());

    m_window->Enable();

    CHECK(m_window->IsEnabled());

    m_window->Enable(false);

    CHECK(!m_window->IsEnabled());
    m_window->Enable();


    wxWindow* const child = new wxWindow(m_window, wxID_ANY);
    CHECK(child->IsEnabled());
    CHECK(child->IsThisEnabled());

    m_window->Disable();
    CHECK(!child->IsEnabled());
    CHECK(child->IsThisEnabled());

    child->Disable();
    CHECK(!child->IsEnabled());
    CHECK(!child->IsThisEnabled());

    m_window->Enable();
    CHECK(!child->IsEnabled());
    CHECK(!child->IsThisEnabled());

    child->Enable();
    CHECK(child->IsEnabled());
    CHECK(child->IsThisEnabled());
}

namespace
{

// Window recording the calls to OnEnabledStateChanged() as a string of "+"
// (enabled) and "-" (disabled) characters.
class EnabledStateTrackingWindow : public wxWindow
{
public:
    explicit EnabledStateTrackingWindow(wxWindow* parent)
        : wxWindow(parent, wxID_ANY)
    {
    }

    // Return the calls made since the last call to this function.
    wxString GetCalls()
    {
        wxString calls;
        calls.swap(m_calls);
        return calls;
    }

protected:
    void OnEnabledStateChanged(bool enabled) override
    {
        m_calls += enabled ? '+' : '-';
    }

private:
    wxString m_calls;
};

} // anonymous namespace

TEST_CASE_METHOD(WindowTestCase, "Window::OnEnabledStateChanged", "[window]")
{
    auto* const parent = new EnabledStateTrackingWindow(m_window);
    auto* const child = new EnabledStateTrackingWindow(parent);

    m_window->Disable();
    CHECK( parent->GetCalls() == "-" );
    CHECK( child->GetCalls() == "-" );

    // Disabling a window inside an already disabled one doesn't change its
    // state, and neither does enabling its parent back.
    parent->Disable();
    CHECK( parent->GetCalls() == "" );
    CHECK( child->GetCalls() == "" );

    m_window->Enable();
    CHECK( parent->GetCalls() == "" );
    CHECK( child->GetCalls() == "" );

    parent->Enable();
    CHECK( parent->GetCalls() == "+" );
    CHECK( child->GetCalls() == "+" );

    // A disabled child is not affected by its parent state.
    child->Disable();
    CHECK( child->GetCalls() == "-" );

    parent->Disable();
    parent->Enable();
    CHECK( parent->GetCalls() == "-+" );
    CHECK( child->GetCalls() == "" );

    child->Enable();
    CHECK( child->GetCalls() == "+" );

    SECTION("Reparent")
    {
        wxWindow* const other = new wxWindow(m_window->GetParent(), wxID_ANY);
        other->Disable();

        parent->Reparent(other);
        CHECK( parent->GetCalls() == "-" );
        CHECK( child->GetCalls() == "-" );

        parent->Reparent(m_window);
        CHECK( parent->GetCalls() == "+" );
        CHECK( child->GetCalls() == "+" );
    }

    SECTION("TLW")
    {
        // The state of the TLW itself is ignored.
        wxWindow* const tlw = wxGetTopLevelParent(m_window);
        tlw->Disable();
        CHECK( parent->GetCalls() == "" );
        CHECK( child->GetCalls() == "" );

        parent->Disable();
        parent->Enable();
        CHECK( parent->GetCalls() == "-+" );
        CHECK( child->GetCalls() == "-+" );

        tlw->Enable();
        CHECK( parent->GetCalls() == "" );
        CHECK( child->GetCalls() == "" );
    }
}

TEST_CASE_METHOD(WindowTestCase, "Window::FindWindowBy", "[window]")
{
    m_window->SetId(wxID_HIGHEST + 1);
    m_window->SetName("name");
    m_window->SetLabel("label");

    CHECK( wxWindow::FindWindowById(wxID_HIGHEST + 1) == m_window );
    CHECK( wxWindow::FindWindowByName("name") == m_window );
    CHECK( wxWindow::FindWindowByLabel("label") == m_window );

    CHECK( wxWindow::FindWindowById(wxID_HIGHEST + 3) == nullptr );
    CHECK( wxWindow::FindWindowByName("noname") == nullptr );
    CHECK( wxWindow::FindWindowByLabel("nolabel") == nullptr );
}

TEST_CASE_METHOD(WindowTestCase, "Window::SizerErrors", "[window][sizer][error]")
{
    wxWindow* const child = new wxWindow(m_window, wxID_ANY);
    auto const sizer1 = make_unique<wxBoxSizer>(wxHORIZONTAL);
    auto const sizer2 = make_unique<wxBoxSizer>(wxHORIZONTAL);

    REQUIRE_NOTHROW( sizer1->Add(child) );
#ifdef __WXDEBUG__
    CHECK_THROWS_AS( sizer1->Add(child), TestAssertFailure );
    CHECK_THROWS_AS( sizer2->Add(child), TestAssertFailure );
#else
    CHECK_NOTHROW( sizer1->Add(child) );
    CHECK_NOTHROW( sizer2->Add(child) );
#endif

    CHECK_NOTHROW( sizer1->Detach(child) );
    CHECK_NOTHROW( sizer2->Add(child) );

    REQUIRE_NOTHROW( delete child );
}

TEST_CASE_METHOD(WindowTestCase, "Window::Refresh", "[window]")
{
    wxWindow* const parent = m_window;

    wxWindow* const child1 = new wxWindow(parent, wxID_ANY, wxPoint(10, 20), wxSize(80, 50));
    wxWindow* const child2 = new wxWindow(parent, wxID_ANY, wxPoint(110, 20), wxSize(80, 50));
    wxWindow* const child3 = new wxWindow(parent, wxID_ANY, wxPoint(210, 20), wxSize(80, 50));

    m_window->SetSize(300, 100);

    // to help see the windows when debugging
    parent->SetBackgroundColour(*wxBLACK);
    child1->SetBackgroundColour(*wxBLUE);
    child2->SetBackgroundColour(*wxRED);
    child3->SetBackgroundColour(*wxGREEN);

    // Notice that using EventCounter here will give incorrect results,
    // so we have to bind each window to a distinct event handler instead.

    bool isParentPainted = false;
    bool isChild1Painted = false;
    bool isChild2Painted = false;
    bool isChild3Painted = false;

    const auto setFlagOnPaint = [](wxWindow* win, bool* flag)
    {
        win->Bind(wxEVT_PAINT, [=](wxPaintEvent&)
        {
            wxPaintDC dc(win);
            *flag = true;
        });
    };

    setFlagOnPaint(parent, &isParentPainted);
    setFlagOnPaint(child1, &isChild1Painted);
    setFlagOnPaint(child2, &isChild2Painted);
    setFlagOnPaint(child3, &isChild3Painted);

    // Ensure that none of the windows needs to be redrawn before calling
    // RefreshRect() below, otherwise child1 could still get repainted even if
    // we don't refresh it. All of them must be painted at least once because
    // they were just created, but just calling wxYield() once is not enough
    // for this, at least under Mac, where painting happens asynchronously and
    // may be postponed until later, so wait until they're actually painted.
    //
    // Note that this also takes care of any repaints still pending for the
    // parent window because another window overlapping it, created by a
    // previously running test, was destroyed, as the entire parent is
    // invalidated by changing its size and background colour above anyhow.
    WaitFor("initial repaint", [&]()
    {
        return isParentPainted &&
               isChild1Painted && isChild2Painted && isChild3Painted;
    });

    // Now initialize/reset the flags before calling RefreshRect()
    isParentPainted =
    isChild1Painted =
    isChild2Painted =
    isChild3Painted = false;

    parent->RefreshRect(wxRect(150, 10, 300, 80));

    WaitFor("parent repaint", [&]() { return isParentPainted; }, 100);

    // child1 should be the only window not to receive the wxEVT_PAINT event
    // because it does not intersect with the refreshed rectangle. However,
    // GTK3 with a native Wayland backend doesn't support partial redraws at
    // all: any invalidation anywhere ends up repainting every window with
    // its own full bounds, so don't check this there.
    if ( !IsRunningUnderWayland() )
        CHECK(isChild1Painted == false);
    CHECK(isParentPainted == true);
    CHECK(isChild2Painted == true);
    CHECK(isChild3Painted == true);
}

#ifdef __WXGTK4__

TEST_CASE_METHOD(WindowTestCase, "Window::RefreshFromPaint", "[window]")
{
    wxWindow* const win = m_window;
    win->SetSize(300, 200);

    wxWindow* const child =
        new wxWindow(win, wxID_ANY, wxPoint(10, 10), wxSize(50, 50));

    int painted = 0;
    int toRefresh = 0;
    win->Bind(wxEVT_PAINT, [&](wxPaintEvent&)
    {
        wxPaintDC dc(win);
        painted++;
        if ( toRefresh )
        {
            toRefresh--;
            win->Refresh();
        }
    });

    bool refreshParent = false;
    child->Bind(wxEVT_PAINT, [&](wxPaintEvent&)
    {
        wxPaintDC dc(child);
        if ( refreshParent )
        {
            refreshParent = false;
            win->Refresh();
        }
    });

    YieldForAWhile(200);

    // Each of these results in another paint event...
    painted = 0;
    toRefresh = 3;
    win->Refresh();
    CHECK( WaitFor("repaints", [&]() { return painted >= 4; }) );

    // ... and nothing else does.
    YieldForAWhile(200);
    CHECK( painted == 4 );

    // The same when it is a child that is being painted.
    painted = 0;
    refreshParent = true;
    child->Refresh();
    CHECK( WaitFor("child paint", [&]() { return !refreshParent; }) );
    CHECK( WaitFor("parent repaint", [&]() { return painted >= 1; }) );
}

#endif // __WXGTK4__

// Window::Refresh above only asks whether a paint event arrived. Code that
// repaints just the damaged part -- the Life demo redraws exactly the cells
// GetUpdateRegion() reports, and has to, since wxClientDC cannot draw outside
// a paint handler on several platforms -- also needs the update region to
// actually cover what was refreshed. Too small a region draws too little, and
// nothing above would notice.
TEST_CASE_METHOD(WindowTestCase, "Window::RefreshRectUpdateRegion", "[window]")
{
    wxWindow* const win = m_window;

    win->SetSize(300, 200);
    win->Refresh();

    wxRect updated;
    bool painted = false;
    win->Bind(wxEVT_PAINT, [&](wxPaintEvent&)
    {
        wxPaintDC dc(win);
        updated = win->GetUpdateRegion().GetBox();
        painted = true;
    });

    // Settle any repaint still owed from the resize above.
    YieldForAWhile();

#ifdef __WXGTK4__
    // Under GTK4 the first partial refresh of a window is still a full
    // repaint: it is what makes wx start keeping the frame that later ones
    // repaint only part of. See wxPizza::invalidate().
    painted = false;
    win->RefreshRect(wxRect(200, 100, 10, 10));
    REQUIRE( WaitFor("first partial repaint", [&]() { return painted; }, 500) );
#endif // __WXGTK4__

    const wxRect refreshed(20, 30, 100, 40);

    painted = false;
    updated = wxRect();
    win->RefreshRect(refreshed);

    REQUIRE( WaitFor("repaint", [&]() { return painted; }, 500) );

    INFO("refreshed "
         << refreshed.x << "," << refreshed.y << " "
         << refreshed.width << "x" << refreshed.height
         << " -- update region "
         << updated.x << "," << updated.y << " "
         << updated.width << "x" << updated.height);
    CHECK( updated.Contains(refreshed) );

#ifdef __WXGTK4__
    // Repainting more than asked is correct, only wasteful, which is why the
    // check above is a Contains(). But GTK4 has no damage region of its own
    // to coarsen this, so anything more than the rectangle means wx went back
    // to repainting the whole window -- the full-window repaint per blink of
    // wxMaxima's cursor that this was measured on.
    CHECK( updated == refreshed );
#endif // __WXGTK4__
}

// Two rectangles refreshed together must not come back as the box around
// both of them: for two opposite corners, as when overlay scrollbars appear
// or disappear, that box is the whole window, and code limiting its drawing to
// GetUpdateRegion() or IsExposed() would then redraw everything.
TEST_CASE_METHOD(WindowTestCase, "Window::RefreshRectsUpdateRegion",
                 "[window]")
{
    wxWindow* const win = m_window;

    SECTION("LTR") { }
#ifdef __WXGTK3__
    // GTK mirrors the paint context for RTL, which must not lose the
    // rectangles. Other ports are not asked: in RTL, wxQt reports an update
    // region that misses part of what RefreshRect() was given.
    SECTION("RTL") { win->SetLayoutDirection(wxLayout_RightToLeft); }
#endif // __WXGTK3__

    win->SetSize(300, 200);
    win->Refresh();

    wxRegion updated;
    bool middleExposed = false;
    bool painted = false;
    win->Bind(wxEVT_PAINT, [&](wxPaintEvent&)
    {
        wxPaintDC dc(win);
        updated = win->GetUpdateRegion();
        middleExposed = win->IsExposed(150, 100);
        painted = true;
    });

    YieldForAWhile();

#ifdef __WXGTK4__
    // Starts the frame being kept, see Window::RefreshRectUpdateRegion.
    painted = false;
    win->RefreshRect(wxRect(150, 100, 10, 10));
    REQUIRE( WaitFor("first partial repaint", [&]() { return painted; }, 500) );
#endif // __WXGTK4__

    const wxRect topLeft(10, 10, 20, 20);
    const wxRect bottomRight(250, 150, 30, 30);

    painted = false;
    updated.Clear();
    win->RefreshRect(topLeft);
    win->RefreshRect(bottomRight);

    REQUIRE( WaitFor("repaint", [&]() { return painted; }, 500) );

    const wxRect box = updated.GetBox();
    INFO("update region box "
         << box.x << "," << box.y << " " << box.width << "x" << box.height);

    // What was refreshed must be repainted, wherever the platform is.
    CHECK( updated.Contains(topLeft) == wxInRegion );
    CHECK( updated.Contains(bottomRight) == wxInRegion );

#ifdef __WXGTK3__
    // GTK passes the damage on as the paint context's clip, rectangle by
    // rectangle, and so must wx; the middle of the window lies in neither.
    CHECK( updated.Contains(150, 100) == wxOutRegion );
    CHECK( !middleExposed );
#endif // __WXGTK3__
}

#if defined(__WXGTK4__)

// The other half of the bargain: a partial repaint must leave everything
// outside the update region as it was. Under GTK4 that is wx's job, since the
// frame being repainted is one wx kept, and a frame that was not kept, or not
// kept up to date, shows here as the old colour disappearing.
TEST_CASE_METHOD(WindowTestCase, "Window::PartialRepaintKeepsTheRest",
                 "[window]")
{
    if ( !wxTestCanReadScreen() )
        return;

    wxWindow* const win = m_window;
    win->SetBackgroundStyle(wxBG_STYLE_PAINT);
    win->SetSize(200, 100);

    // The paint handler fills the whole window with one colour; only the
    // update region decides how much of it reaches the screen.
    wxColour fill = *wxRED;
    bool painted = false;
    win->Bind(wxEVT_PAINT, [&](wxPaintEvent&)
    {
        wxPaintDC dc(win);
        dc.SetBrush(wxBrush(fill));
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.DrawRectangle(win->GetClientSize());
        painted = true;
    });

    const auto colourAt = [win](int x, int y)
    {
        // Give the display server the frame the paint event produced.
        YieldForAWhile(200);
        const wxImage img = wxTestCaptureWindow(win).ConvertToImage();
        return wxColour(img.GetRed(x, y), img.GetGreen(x, y),
                        img.GetBlue(x, y));
    };

    // The control: whatever is read back later is only evidence if reading
    // back finds what was painted at all.
    REQUIRE( wxTestWaitForPaint(win) );
    REQUIRE( colourAt(150, 50) == *wxRED );

    // Starts the frame being kept, see Window::RefreshRectUpdateRegion.
    painted = false;
    win->RefreshRect(wxRect(0, 0, 10, 10));
    REQUIRE( WaitFor("first partial repaint", [&]() { return painted; }, 500) );

    fill = *wxBLUE;
    painted = false;
    win->RefreshRect(wxRect(0, 0, 100, 100));
    REQUIRE( WaitFor("partial repaint", [&]() { return painted; }, 500) );

    CHECK( colourAt(50, 50) == *wxBLUE );
    CHECK( colourAt(150, 50) == *wxRED );

    // And a full refresh still repaints everything.
    fill = *wxGREEN;
    REQUIRE( wxTestWaitForPaint(win) );
    CHECK( colourAt(150, 50) == *wxGREEN );
}

// A child sized to nothing must disappear from the screen, and come back when
// it is given a size again, while still counting as shown in between: it is
// the size that hides it, not Show().
//
// GTK4 only, as reading the screen back is not reliable enough elsewhere:
// under GTK+ 3 and Xvfb, wxScreenDC went on reading the hidden child's red
// for the whole second that the screen itself showed the parent's blue.
TEST_CASE_METHOD(WindowTestCase, "Window::ZeroSize", "[window]")
{
    if ( !wxTestCanReadScreen() )
        return;

    wxWindow* const parent = m_window;
    parent->SetSize(200, 100);
    parent->SetBackgroundStyle(wxBG_STYLE_PAINT);
    parent->Bind(wxEVT_PAINT, [parent](wxPaintEvent&)
    {
        wxPaintDC dc(parent);
        dc.SetBrush(*wxBLUE_BRUSH);
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.DrawRectangle(parent->GetClientSize());
    });

    wxWindow* const child = new wxWindow(parent, wxID_ANY,
                                         wxPoint(0, 0), wxSize(100, 100));
    child->SetBackgroundStyle(wxBG_STYLE_PAINT);
    child->Bind(wxEVT_PAINT, [child](wxPaintEvent&)
    {
        wxPaintDC dc(child);
        dc.SetBrush(*wxRED_BRUSH);
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.DrawRectangle(child->GetClientSize());
    });

    const auto colourAt = [parent](int x, int y)
    {
        YieldForAWhile(200);
        const wxImage img = wxTestCaptureWindow(parent).ConvertToImage();
        return wxColour(img.GetRed(x, y), img.GetGreen(x, y),
                        img.GetBlue(x, y));
    };

    // The control: both colours have to be readable before the absence of
    // one of them means anything.
    REQUIRE( wxTestWaitForPaint(parent) );
    REQUIRE( colourAt(50, 50) == *wxRED );
    REQUIRE( colourAt(150, 50) == *wxBLUE );

    child->SetSize(0, 0);
    CHECK( child->GetSize() == wxSize(0, 0) );
    CHECK( child->IsShown() );
    REQUIRE( wxTestWaitForPaint(parent) );
    CHECK( colourAt(50, 50) == *wxBLUE );

    child->SetSize(100, 100);
    CHECK( colourAt(50, 50) == *wxRED );

    // Not only drawn again from what it painted last, but repainted when
    // asked to. Both depend on the parent being redrawn once the child has a
    // size again, see wxPizza::size_allocate_child().
    CHECK( wxTestWaitForPaint(child) );
}

#endif // __WXGTK4__

#ifdef __WXGTK4__

// A window given a size has to report that size back, whatever GTK would
// rather draw. Without this, a clamp in wxPizza::size_allocate_child() that
// keeps a child at least its GTK minimum quietly replaced any smaller size
// with that minimum -- and since the size_allocate handler reads wx's own
// m_height back out of the allocation, GetSize() then reported the
// replacement. An application placing siblings by hand got overlapping
// controls under GTK4 and not under GTK+ 2 or GTK+ 3, which both report the
// size that was asked for.
TEST_CASE_METHOD(WindowTestCase, "wxWindow::SetSizeIsHonoured", "[window][size]")
{
    // A button with a real label has a native minimum size well above what is
    // asked for below. The fixture destroys it with the rest of the children.
    wxButton* const button =
        new wxButton(wxTheApp->GetTopWindow(), wxID_ANY,
                     "A button with a fairly long label");

    // GTK warns once here, and is meant to:
    //   gtk_widget_size_allocate(): attempt to allocate GtkLabel label
    //   with width -24 and height -6
    // The button gets the 10x4 it was asked for, and Adwaita's button padding
    // (17px each side, 5px above and below) leaves its label that much less
    // than nothing. Honouring the size and never allocating below a widget's
    // minimum cannot both hold; wx promises the first. Removing the warning
    // means reinstating the clamp described above, which is the fault this
    // case exists to catch. See #256.
    button->SetSize(0, 0, 10, 4);
    YieldForAWhile();

    CHECK( button->GetSize() == wxSize(10, 4) );
}

// A window's background colour is its own, and the controls it holds keep
// theirs.
//
// The invariant is not GTK4's, but this is where it broke. GTK4 has no
// per-widget CSS providers, so wx puts its rules on the display under a class
// of the window's own, and "*" was expanded to that class and its descendants
// -- which is every node below the window, the controls it contains included.
// A panel given a colour painted every unstyled control on it: entries stopped
// being white, buttons stopped looking like buttons. See #243.
//
// The check is on the screen because that is where the fault was: the wx-side
// values were right throughout, and every geometry and value assertion in this
// file passed while a panel was repainting the controls on it.
TEST_CASE_METHOD(WindowTestCase, "wxWindow::BackgroundStaysInTheWindow",
                 "[window][colour]")
{
    // Nothing to read on a display that does not let a client see the screen.
    if ( wxGTKImpl::IsWayland(nullptr) )
        return;

    wxWindow* const parent = wxTheApp->GetTopWindow();

    // Unmissable, and nothing a theme would arrive at on its own.
    const wxColour garish(255, 0, 255);

    wxPanel* const panel = new wxPanel(parent, wxID_ANY,
                                       wxPoint(0, 0), wxSize(200, 60));
    panel->SetBackgroundColour(garish);

    // Left alone, so that what it shows is the theme's or the panel's and
    // nothing of its own.
    wxTextCtrl* const text = new wxTextCtrl(panel, wxID_ANY, wxString(),
                                            wxPoint(20, 15), wxSize(120, 30));

    panel->Show();
    wxTestWaitForPaint(text);

    const wxBitmap shot = wxTestCaptureWindow(text);
    REQUIRE( shot.IsOk() );

    const wxImage img = shot.ConvertToImage();
    REQUIRE( img.IsOk() );

    const int x = img.GetWidth() / 2;
    const int y = img.GetHeight() / 2;
    const wxColour read(img.GetRed(x, y), img.GetGreen(x, y), img.GetBlue(x, y));

    INFO("read back " << read.GetAsString(wxC2S_HTML_SYNTAX)
         << ", the panel is " << garish.GetAsString(wxC2S_HTML_SYNTAX));

    CHECK( read != garish );
}

// A style set while the window was off screen has to be there when it arrives
// on it.
//
// Under GTK4 it was not. A widget measured while it is not on screen keeps the
// style that measurement computed, and a later load of the rules behind it
// does not replace it -- so a colour set after a font, which is a second load,
// never took effect. wxStaticText is the control it shows on, because it is the
// one that measures itself in SetFont(), and only the window styled last before
// its frame was shown was affected: styling anything else afterwards rescued
// the ones before it. See #245.
TEST_CASE_METHOD(WindowTestCase, "wxWindow::StyleSetWhileHiddenTakesEffect",
                 "[window][colour]")
{
    if ( wxGTKImpl::IsWayland(nullptr) )
        return;

    const wxColour garish(255, 0, 255);

    // A frame of its own, because the fault needs a window that is not yet on
    // screen and the test frame is on it.
    std::unique_ptr<wxFrame> frame(
        new wxFrame(wxTheApp->GetTopWindow(), wxID_ANY, "hidden style",
                    wxPoint(60, 60), wxSize(260, 100)));

    wxStaticText* const text = new wxStaticText(frame.get(), wxID_ANY, "text",
                                                wxPoint(10, 10), wxSize(200, 50));

    // This order and no other: SetFont() makes wxStaticText measure itself,
    // which is what computes the style that then went stale, and the colour
    // arrives in the load after it.
    wxFont font = text->GetFont();
    font.SetPointSize(font.GetPointSize() + 4);
    text->SetFont(font);
    text->SetBackgroundColour(garish);

    frame->Show();
    wxTestWaitForPaint(text);

    // Any of it will do: with the fault there is none of the colour at all,
    // and the middle of the label may be under a glyph.
    int found = 0;
    wxStopWatch sw;
    for ( ;; )
    {
        const wxBitmap shot = wxTestCaptureWindow(text);
        const wxImage img = shot.IsOk() ? shot.ConvertToImage() : wxImage();

        if ( img.IsOk() )
        {
            for ( int y = 0; y < img.GetHeight() && !found; ++y )
            {
                for ( int x = 0; x < img.GetWidth(); ++x )
                {
                    if ( img.GetRed(x, y) == garish.Red() &&
                         img.GetGreen(x, y) == garish.Green() &&
                         img.GetBlue(x, y) == garish.Blue() )
                    {
                        found = 1;
                        break;
                    }
                }
            }
        }

        if ( found || sw.Time() >= 5000 )
            break;

        for ( int n = 0; n < 10; ++n )
        {
            wxYield();
            wxMilliSleep(25);
        }
    }

    CHECK( found );
}

#endif // __WXGTK4__

#if defined(__WXMSW__) && wxUSE_ACCESSIBILITY

TEST_CASE("Window::AccessibleName", "[window][accessibility]")
{
    auto button = make_unique<wxButton>(wxTheApp->GetTopWindow(), wxID_ANY, "Label");
    button->SetAccessibleName("Name");

    IAccessible* acc = nullptr;
    REQUIRE( ::AccessibleObjectFromWindow(GetHwndOf(button.get()),
                                          static_cast<DWORD>(OBJID_CLIENT),
                                          IID_IAccessible,
                                          reinterpret_cast<void**>(&acc)) == S_OK );

    VARIANT self;
    self.vt = VT_I4;
    self.lVal = CHILDID_SELF;

    wxBasicString name;
    CHECK( acc->get_accName(self, name.ByRef()) == S_OK );
    CHECK( wxString(name) == "Name" );

    button->SetAccessibleName(wxString());
    wxBasicString defaultName;
    CHECK( acc->get_accName(self, defaultName.ByRef()) == S_OK );
    CHECK( wxString(defaultName) == "Label" );

    acc->Release();
}

#endif // __WXMSW__ && wxUSE_ACCESSIBILITY

#if defined(__WXGTK4__) && wxUSE_ACCESSIBILITY

// The tests below stand in for an assistive technology walking the GTK4
// accessibility tree while wx is still answering questions about it. GTK 4.18
// and later do exactly that on their own: setting the parent of a virtual
// child realizes its AT-SPI context, and realizing it walks the parent's
// children to find the new one's index. GTK 4.14 does not, so the walk is
// started from inside the wxAccessible instead, which reaches the same code
// at the same moment on any GTK.
namespace
{

class ReentrantAccessible;

// Counts what happened during one test, so that each check can name what it
// is about.
struct ReentrancyStats
{
    // Calls that reached a child object after its parent had replaced it.
    int callsOnRetired = 0;

    // How deeply walks started from inside a walk nested, at most.
    int maxWalkDepth = 0;

    int walkDepth = 0;
};

// The objects a wxGrid hands out for its cells: one at a time, replaced
// whenever a different child is asked about. wxGridAccessible deletes the old
// one; these are kept alive and marked instead, so that a call reaching one
// can be counted rather than crash.
class TransientChild : public wxAccessible
{
public:
    TransientChild(wxWindow* win, ReentrantAccessible* parent, int childId)
        : wxAccessible(win), m_parent(parent), m_childId(childId)
    {
    }

    void Retire() { m_retired = true; }

    wxAccStatus GetName(int childId, wxString* name) override;
    wxAccStatus GetDescription(int childId, wxString* description) override;
    wxAccStatus GetRole(int childId, wxAccRole* role) override;
    wxAccStatus GetState(int childId, long* state) override;

private:
    void Called();

    ReentrantAccessible* const m_parent;
    const int m_childId;
    bool m_retired = false;
};

class ReentrantAccessible : public wxAccessible
{
public:
    enum { CHILD_COUNT = 8 };

    ReentrantAccessible(wxWindow* win, ReentrancyStats& stats)
        : wxAccessible(win), m_stats(stats)
    {
    }

    ~ReentrantAccessible()
    {
        for ( auto* child : m_graveyard )
            delete child;
        delete m_current;
    }

    ReentrancyStats& GetStats() { return m_stats; }

    // Walk the accessible children of the window as GTK would, and return
    // the labels found, in order.
    wxVector<wxString> Walk()
    {
        wxVector<wxString> labels;

        m_stats.walkDepth++;
        if ( m_stats.walkDepth > m_stats.maxWalkDepth )
            m_stats.maxWalkDepth = m_stats.walkDepth;

        GtkAccessible* const widget =
            GTK_ACCESSIBLE(GetWindow()->GetConnectWidget());
        for ( GtkAccessible* child =
                gtk_accessible_get_first_accessible_child(widget);
              child; )
        {
            labels.push_back(G_OBJECT_TYPE_NAME(child));

            GtkAccessible* const next =
                gtk_accessible_get_next_accessible_sibling(child);
            g_object_unref(child);
            child = next;
        }

        m_stats.walkDepth--;

        return labels;
    }

    // Set to walk the tree from inside the answers, as GTK 4.18 does.
    bool m_walkWhenAsked = false;

    wxAccStatus GetChildCount(int* childCount) override
    {
        *childCount = CHILD_COUNT;
        return wxACC_OK;
    }

    wxAccStatus GetChild(int childId, wxAccessible** child) override
    {
        if ( childId == wxACC_SELF )
        {
            *child = this;
            return wxACC_OK;
        }

        if ( !m_current || m_currentId != childId )
        {
            if ( m_current )
            {
                m_current->Retire();
                m_graveyard.push_back(m_current);
            }

            m_current = new TransientChild(GetWindow(), this, childId);
            m_currentId = childId;
        }

        *child = m_current;
        return wxACC_OK;
    }

    wxAccStatus GetRole(int childId, wxAccRole* role) override
    {
        *role = childId == wxACC_SELF ? wxROLE_SYSTEM_TABLE
                                      : wxROLE_SYSTEM_CELL;
        return wxACC_OK;
    }

    wxAccStatus GetFocus(int* childId, wxAccessible** child) override
    {
        *childId = m_focus;
        *child = nullptr;
        return wxACC_OK;
    }

    int m_focus = 0;

private:
    ReentrancyStats& m_stats;

    TransientChild* m_current = nullptr;
    int m_currentId = 0;
    wxVector<TransientChild*> m_graveyard;
};

void TransientChild::Called()
{
    if ( m_retired )
        m_parent->GetStats().callsOnRetired++;
}

wxAccStatus TransientChild::GetName(int WXUNUSED(childId), wxString* name)
{
    Called();

    // Build the name before walking: the walk may replace this object, and
    // the point of the test is what wx does with it afterwards.
    *name = wxString::Format("child %d", m_childId);

    if ( m_parent->m_walkWhenAsked )
        m_parent->Walk();

    return wxACC_OK;
}

wxAccStatus TransientChild::GetDescription(int WXUNUSED(childId),
                                           wxString* description)
{
    Called();
    *description = wxString::Format("description %d", m_childId);
    return wxACC_OK;
}

wxAccStatus TransientChild::GetRole(int WXUNUSED(childId), wxAccRole* role)
{
    Called();
    *role = wxROLE_SYSTEM_CELL;
    return wxACC_OK;
}

wxAccStatus TransientChild::GetState(int WXUNUSED(childId), long* state)
{
    Called();
    *state = wxACC_STATE_SYSTEM_SELECTABLE;
    return wxACC_OK;
}

// Read a child's label back out of GTK's cache.
bool HasLabel(GtkAccessible* accessible, const char* label)
{
    char* const message = gtk_test_accessible_check_property(
        accessible, GTK_ACCESSIBLE_PROPERTY_LABEL, label);
    const bool ok = message == nullptr;
    g_free(message);
    return ok;
}

} // anonymous namespace

TEST_CASE("Window::AccessibleReentrantWalk", "[window][accessibility]")
{
    auto win = make_unique<wxWindow>(wxTheApp->GetTopWindow(), wxID_ANY);

    ReentrancyStats stats;
    auto* const acc = new ReentrantAccessible(win.get(), stats);
    win->SetAccessible(acc);

    // Hand the window's own description to GTK, which is also what connects
    // the wxAccessible to the widget. wxGrid gets this from the creation
    // event it reports.
    acc->Update();

    acc->m_walkWhenAsked = true;

    SECTION("Walk")
    {
        // The first walk builds the children, and every child answers its
        // questions by walking again.
        acc->Walk();
    }

    SECTION("Focus")
    {
        // Moving the focus to a child before anything has walked builds that
        // child first, alone -- which is what a click in a wxGrid does.
        acc->m_focus = 3;
        wxAccessible::NotifyEvent(wxACC_EVENT_OBJECT_FOCUS, win.get(),
                                  wxOBJID_CLIENT, 3);
    }

    SECTION("Selection")
    {
        acc->Walk();

        // Once built, a selection change refreshes every child.
        acc->m_focus = 2;
        wxAccessible::NotifyEvent(wxACC_EVENT_OBJECT_SELECTIONWITHIN,
                                  win.get(), wxOBJID_CLIENT, wxACC_SELF);
    }

    acc->m_walkWhenAsked = false;

    // The control: the walk has to have happened at all, and reached every
    // child, or the checks below would pass for a tree nobody looked at.
    REQUIRE( stats.maxWalkDepth >= 1 );

    // With a real AT-SPI context, wx builds the children from the event loop
    // rather than inside the walk asking for them, see RequestChildren() in
    // src/gtk/accessgtk.cpp, so let it run.
    wxVector<wxString> types;
    WaitFor("accessible children", [&]() {
        types = acc->Walk();
        return types.size() == size_t(ReentrantAccessible::CHILD_COUNT);
    });
    REQUIRE( types.size() == size_t(ReentrantAccessible::CHILD_COUNT) );
    for ( const wxString& type : types )
        CHECK( type == "wxGtkAccChild" );

    // And the children carry what they were asked for, so the answers that
    // were given while the tree was being walked arrived where they belong.
    GtkAccessible* child = gtk_accessible_get_first_accessible_child(
        GTK_ACCESSIBLE(win->GetConnectWidget()));
    for ( int n = 1; child; n++ )
    {
        INFO("child " << n);
        CHECK( HasLabel(child, wxString::Format("child %d", n).utf8_str()) );

        GtkAccessible* const next =
            gtk_accessible_get_next_accessible_sibling(child);
        g_object_unref(child);
        child = next;
    }

    // wxGrid deletes the object it replaces, so a call reaching one is a
    // use after free there.
    CHECK( stats.callsOnRetired == 0 );

    // Building the children must not be started again from inside building
    // them: with one level of nesting per child, a large wxGrid runs out of
    // stack, and each level walks the whole tree again.
    CHECK( stats.maxWalkDepth <= 2 );
}

TEST_CASE("Window::AccessibleChildBoundsInsideBorder",
          "[window][accessibility]")
{
    // A wxAccessible with one child, which it places at a fixed point of the
    // window's client area.
    class OneChild : public wxAccessible
    {
    public:
        explicit OneChild(wxWindow* win) : wxAccessible(win) { }

        wxAccStatus GetChildCount(int* childCount) override
        {
            *childCount = 1;
            return wxACC_OK;
        }

        wxAccStatus GetRole(int childId, wxAccRole* role) override
        {
            *role = childId == wxACC_SELF ? wxROLE_SYSTEM_LIST
                                          : wxROLE_SYSTEM_LISTITEM;
            return wxACC_OK;
        }

        wxAccStatus GetLocation(wxRect& rect, int childId) override
        {
            if ( childId == wxACC_SELF )
                return wxACC_NOT_IMPLEMENTED;

            rect = wxRect(GetWindow()->ClientToScreen(wxPoint(10, 5)),
                          wxSize(50, 20));
            return wxACC_OK;
        }
    };

    auto win = make_unique<wxWindow>(wxTheApp->GetTopWindow(), wxID_ANY,
                                     wxDefaultPosition, wxSize(200, 100),
                                     wxBORDER_SIMPLE);
    auto* const acc = new OneChild(win.get());
    win->SetAccessible(acc);
    acc->Update();

    GtkBorder border;
    WX_PIZZA(win->GetConnectWidget())->get_border(border);

    // The control: the case is only about something if there is a border.
    REQUIRE( border.left > 0 );

    GtkAccessible* child = nullptr;
    WaitFor("accessible child", [&]() {
        g_clear_object(&child);
        child = gtk_accessible_get_first_accessible_child(
                    GTK_ACCESSIBLE(win->GetConnectWidget()));
        return child != nullptr;
    });
    REQUIRE( child );

    // GTK wants the bounds relative to the widget, whose client area starts
    // inside the border.
    int x = -1, y = -1, w = -1, h = -1;
    CHECK( gtk_accessible_get_bounds(child, &x, &y, &w, &h) );
    CHECK( wxRect(x, y, w, h) ==
            wxRect(10 + border.left, 5 + border.top, 50, 20) );

    g_object_unref(child);
}

TEST_CASE("Window::AccessibleDestroyEvent", "[window][accessibility]")
{
    // A window being destroyed is reported to the accessibility layer, and
    // that report must not give it a wxAccessible it did not have: under
    // wxGrid's destructor that made a second, half-destructed one.
    class DescribedWindow : public wxWindow
    {
    public:
        explicit DescribedWindow(wxWindow* parent)
            : wxWindow(parent, wxID_ANY)
        {
        }

        int m_created = 0;

    protected:
        wxAccessible* CreateAccessible() override
        {
            m_created++;
            return new wxAccessible(this);
        }
    };

    auto win = make_unique<DescribedWindow>(wxTheApp->GetTopWindow());

    wxAccessible::NotifyEvent(wxACC_EVENT_OBJECT_DESTROY, win.get(),
                              wxOBJID_CLIENT, wxACC_SELF);

    CHECK( win->m_created == 0 );
    CHECK( win->GetAccessible() == nullptr );

    // The control: any other event does create it, so the window above
    // really was one that would have been given an accessible.
    wxAccessible::NotifyEvent(wxACC_EVENT_OBJECT_NAMECHANGE, win.get(),
                              wxOBJID_CLIENT, wxACC_SELF);

    CHECK( win->m_created == 1 );
    CHECK( win->GetAccessible() != nullptr );
}

#endif // __WXGTK4__ && wxUSE_ACCESSIBILITY

#ifdef __WXGTK4__

// The functions in wx/private/access.h describe the parts of a custom-drawn
// control that have no window of their own to the assistive technologies.
// The library's own generic controls call them in every build, with or
// without wxUSE_ACCESSIBILITY, and these tests check what GTK is told.

namespace
{

// The accessible children of the window, as GTK walks them.
std::vector<GtkAccessible*> GetAccessibleChildren(GtkAccessible* parent)
{
    std::vector<GtkAccessible*> children;
    for ( GtkAccessible* child =
            gtk_accessible_get_first_accessible_child(parent);
          child; )
    {
        children.push_back(child);

        GtkAccessible* const next =
            gtk_accessible_get_next_accessible_sibling(child);
        g_object_unref(child);
        child = next;
    }

    // The window keeps them alive: the references dropped above were only
    // the ones handed out by the walk.
    return children;
}

std::vector<GtkAccessible*> GetAccessibleChildren(wxWindow* win)
{
    return GetAccessibleChildren(GTK_ACCESSIBLE(win->GetConnectWidget()));
}

// Whether the child is one of the elements rather than a real widget.
bool IsElement(GtkAccessible* accessible)
{
    return !GTK_IS_WIDGET(accessible);
}

bool HasElementLabel(GtkAccessible* accessible, const char* label)
{
    char* const message = gtk_test_accessible_check_property(
        accessible, GTK_ACCESSIBLE_PROPERTY_LABEL, label);
    const bool ok = message == nullptr;
    g_free(message);
    return ok;
}

bool HasIntRelation(GtkAccessible* accessible,
                    GtkAccessibleRelation relation, int value)
{
    char* const message =
        gtk_test_accessible_check_relation(accessible, relation, value);
    const bool ok = message == nullptr;
    g_free(message);
    return ok;
}

bool IsSelected(GtkAccessible* accessible)
{
    char* const message = gtk_test_accessible_check_state(
        accessible, GTK_ACCESSIBLE_STATE_SELECTED, TRUE);
    const bool ok = message == nullptr;
    g_free(message);
    return ok;
}

// Whether the widget names this element as the item standing in for it.
bool IsActiveDescendant(GtkWidget* widget, GtkAccessible* accessible)
{
    char* const message = gtk_test_accessible_check_relation(
        GTK_ACCESSIBLE(widget), GTK_ACCESSIBLE_RELATION_ACTIVE_DESCENDANT,
        accessible);
    const bool ok = message == nullptr;
    g_free(message);
    return ok;
}

wxRect GetBounds(GtkAccessible* accessible)
{
    int x = -1, y = -1, w = -1, h = -1;
    if ( !gtk_accessible_get_bounds(accessible, &x, &y, &w, &h) )
        return wxRect();
    return wxRect(x, y, w, h);
}

} // anonymous namespace

TEST_CASE("Window::AccessibleElements", "[window][accessibility]")
{
    auto win = make_unique<wxWindow>(wxTheApp->GetTopWindow(), wxID_ANY,
                                     wxDefaultPosition, wxSize(200, 100));
    wxButton* const button = new wxButton(win.get(), wxID_ANY, "Button");

    // The control: without elements, the window's children are its real
    // ones, and the walk finds them -- otherwise "no elements" below would
    // prove nothing.
    std::vector<GtkAccessible*> children = GetAccessibleChildren(win.get());
    REQUIRE( children.size() == 1 );
    CHECK( children[0] == GTK_ACCESSIBLE(button->GetHandle()) );

    wxPrivate::AccessibleElements elements;
    elements.emplace_back("first", wxRect(0, 0, 50, 20));
    elements.emplace_back("second", wxRect(50, 0, 60, 20));
    wxPrivate::SetAccessibleElements(win.get(), elements);

    children = GetAccessibleChildren(win.get());
    REQUIRE( children.size() == 3 );
    REQUIRE( IsElement(children[0]) );
    REQUIRE( IsElement(children[1]) );
    CHECK( children[2] == GTK_ACCESSIBLE(button->GetHandle()) );

    CHECK( HasElementLabel(children[0], "first") );
    CHECK( HasElementLabel(children[1], "second") );
    CHECK( gtk_test_accessible_has_role(children[0],
                                        GTK_ACCESSIBLE_ROLE_LABEL) );
    CHECK( GetBounds(children[1]) == wxRect(50, 0, 60, 20) );

    // Each element knows where it is, which GTK uses to find its index.
    GtkAccessible* parent = gtk_accessible_get_accessible_parent(children[1]);
    CHECK( parent == GTK_ACCESSIBLE(win->GetConnectWidget()) );
    g_clear_object(&parent);

    // Updating them keeps the objects, so that a screen reader positioned
    // on one stays there.
    GtkAccessible* const first = children[0];
    elements.pop_back();
    elements[0].label = "renamed";
    wxPrivate::SetAccessibleElements(win.get(), elements);

    children = GetAccessibleChildren(win.get());
    REQUIRE( children.size() == 2 );
    CHECK( children[0] == first );
    CHECK( HasElementLabel(children[0], "renamed") );
    CHECK( children[1] == GTK_ACCESSIBLE(button->GetHandle()) );

    // An element GTK still holds on to answers harmlessly once removed.
    g_object_ref(first);
    wxPrivate::SetAccessibleElements(win.get(), {});

    children = GetAccessibleChildren(win.get());
    REQUIRE( children.size() == 1 );
    CHECK( children[0] == GTK_ACCESSIBLE(button->GetHandle()) );

    CHECK( gtk_accessible_get_accessible_parent(first) == nullptr );
    CHECK( gtk_accessible_get_next_accessible_sibling(first) == nullptr );
    g_object_unref(first);
}

TEST_CASE("Window::AccessibleElementsInsideBorder", "[window][accessibility]")
{
    auto win = make_unique<wxWindow>(wxTheApp->GetTopWindow(), wxID_ANY,
                                     wxDefaultPosition, wxSize(200, 100),
                                     wxBORDER_SIMPLE);

    GtkBorder border;
    WX_PIZZA(win->GetConnectWidget())->get_border(border);

    // The control: the case is only about something if there is a border.
    REQUIRE( border.left > 0 );
    REQUIRE( border.top > 0 );

    wxPrivate::AccessibleElements elements;
    elements.emplace_back("field", wxRect(10, 5, 50, 20));
    wxPrivate::SetAccessibleElements(win.get(), elements);

    const std::vector<GtkAccessible*>
        children = GetAccessibleChildren(win.get());
    REQUIRE( children.size() == 1 );

    // GTK wants the bounds relative to the widget, and the element's are in
    // client coordinates, which start inside the border.
    CHECK( GetBounds(children[0]) ==
            wxRect(10 + border.left, 5 + border.top, 50, 20) );
}

TEST_CASE("Window::AccessibleTable", "[window][accessibility]")
{
    auto win = make_unique<wxWindow>(wxTheApp->GetTopWindow(), wxID_ANY,
                                     wxDefaultPosition, wxSize(200, 100));
    GtkWidget* const widget = win->GetConnectWidget();

    wxPrivate::AccessibleRows rows;
    for ( long n = 0; n < 3; n++ )
    {
        wxPrivate::AccessibleRow row(n + 10, wxRect(0, 20*n, 200, 20));
        row.cells.emplace_back(wxString::Format("name %ld", n),
                               wxRect(0, 20*n, 100, 20));
        row.cells.emplace_back(wxString::Format("value %ld", n),
                               wxRect(100, 20*n, 100, 20));
        row.selected = n == 1;
        rows.push_back(row);
    }

    wxPrivate::SetAccessibleTable(win.get(), rows, 50);

    // The window says it is a list, in its role description: GTK does not
    // let a widget's role change once it has an AT context.
    char* const description = gtk_test_accessible_check_property(
        GTK_ACCESSIBLE(widget), GTK_ACCESSIBLE_PROPERTY_ROLE_DESCRIPTION,
        "list");
    CHECK( description == nullptr );
    g_free(description);

    const std::vector<GtkAccessible*>
        children = GetAccessibleChildren(win.get());
    REQUIRE( children.size() == 3 );

    for ( size_t n = 0; n < children.size(); n++ )
    {
        INFO("row " << n);
        GtkAccessible* const row = children[n];

        CHECK( gtk_test_accessible_has_role(row,
                                            GTK_ACCESSIBLE_ROLE_LIST_ITEM) );

        // A row is read as a whole when it gets the focus.
        CHECK( HasElementLabel(row,
            wxString::Format("name %zu, value %zu", n, n).utf8_str()) );

        // Its place is in the whole control, not among the rows shown.
        CHECK( HasIntRelation(row, GTK_ACCESSIBLE_RELATION_POS_IN_SET,
                              int(n) + 11) );
        CHECK( HasIntRelation(row, GTK_ACCESSIBLE_RELATION_SET_SIZE, 50) );

        CHECK( IsSelected(row) == (n == 1) );

        const std::vector<GtkAccessible*> cells = GetAccessibleChildren(row);
        REQUIRE( cells.size() == 2 );
        CHECK( HasElementLabel(cells[1],
                    wxString::Format("value %zu", n).utf8_str()) );

        // Relative to the row, which is the cell's parent.
        CHECK( GetBounds(cells[1]) == wxRect(100, 0, 100, 20) );
    }

    // The current row is the active descendant, the ARIA way of saying which
    // item of a composite widget stands in for it.
    wxPrivate::SetAccessibleCurrentRow(win.get(), 11);
    CHECK( IsActiveDescendant(widget, children[1]) );

    wxPrivate::SetAccessibleCurrentRow(win.get(), 12);
    CHECK( IsActiveDescendant(widget, children[2]) );
    CHECK( !IsActiveDescendant(widget, children[1]) );

    // Focus is a state GTK asks for, and only the current row has it, and
    // only while the window has the focus.
    win->SetFocus();
    if ( WaitFor("window to get focus",
                 [&]() { return wxWindow::FindFocus() == win.get(); }) )
    {
        CHECK( gtk_accessible_get_platform_state(children[2],
                    GTK_ACCESSIBLE_PLATFORM_STATE_FOCUSED) );
        CHECK( !gtk_accessible_get_platform_state(children[1],
                    GTK_ACCESSIBLE_PLATFORM_STATE_FOCUSED) );
    }

    // Scrolling changes which rows are shown, and the selection moves.
    rows.erase(rows.begin());
    rows[0].selected = false;
    wxPrivate::SetAccessibleTable(win.get(), rows, 50);

    const std::vector<GtkAccessible*> after = GetAccessibleChildren(win.get());
    REQUIRE( after.size() == 2 );
    CHECK( !IsSelected(after[0]) );
    CHECK( HasIntRelation(after[0], GTK_ACCESSIBLE_RELATION_POS_IN_SET, 12) );

    wxPrivate::SetAccessibleCurrentRow(win.get(), -1);
    CHECK( !IsActiveDescendant(widget, after[1]) );
}

#if wxUSE_STATUSBAR

TEST_CASE("wxStatusBar::AccessibleFields", "[window][accessibility]")
{
    auto frame = make_unique<wxFrame>(nullptr, wxID_ANY, "status bar");
    wxStatusBar* const sb = frame->CreateStatusBar(2);
    sb->SetStatusText("left field", 0);
    sb->SetStatusText("right field", 1);
    frame->Show();

    // The status bar fields are drawn, not windows, and this is all a screen
    // reader can know about them.
    std::vector<GtkAccessible*> fields;
    WaitFor("status bar fields", [&]() {
        fields = GetAccessibleChildren(sb);
        return fields.size() == 2;
    });

    REQUIRE( fields.size() == 2 );
    CHECK( HasElementLabel(fields[0], "left field") );
    CHECK( HasElementLabel(fields[1], "right field") );

    sb->SetStatusText("changed", 1);
    CHECK( HasElementLabel(GetAccessibleChildren(sb)[1], "changed") );
}

#endif // wxUSE_STATUSBAR

#if wxUSE_LISTCTRL

TEST_CASE("wxListCtrl::AccessibleRows", "[window][accessibility]")
{
    auto list = make_unique<wxListCtrl>(wxTheApp->GetTopWindow(), wxID_ANY,
                                        wxDefaultPosition, wxSize(300, 200),
                                        wxLC_REPORT);
    list->AppendColumn("Name");
    list->AppendColumn("Value");
    for ( int n = 0; n < 3; n++ )
    {
        list->InsertItem(n, wxString::Format("item %d", n));
        list->SetItem(n, 1, wxString::Format("value %d", n));
    }

    // The items are described when they are drawn, by the window inside the
    // control showing them.
    list->Refresh();

    std::vector<GtkAccessible*> rows;
    WaitFor("list rows", [&]() {
        rows.clear();
        for ( wxWindow* child : list->GetChildren() )
        {
            for ( GtkAccessible* acc : GetAccessibleChildren(child) )
            {
                if ( IsElement(acc) )
                    rows.push_back(acc);
            }
        }
        return rows.size() == 3;
    });

    REQUIRE( rows.size() == 3 );
    CHECK( HasElementLabel(rows[2], "item 2, value 2") );
    CHECK( HasIntRelation(rows[2], GTK_ACCESSIBLE_RELATION_SET_SIZE, 3) );
}

#endif // wxUSE_LISTCTRL

#endif // __WXGTK4__

#if defined(__WXGTK4__) && wxUSE_SCROLLBAR

// GTK 4 sends wxEVT_SCROLL_THUMBRELEASE from an idle callback queued when the
// mouse button is let go, and the scrollbar may be gone by the time it runs.
// The release is fed to wxScrollBar's own click gesture, as GTK would.
TEST_CASE("wxScrollBar::DestroyedBeforeThumbRelease", "[scrollbar][gtk]")
{
    // Presses the thumb, drags it and lets go, which queues the idle
    // callback, then returns without letting it run.
    const auto dragAndRelease = [](wxScrollBar* sb)
    {
        GtkGesture* gesture = nullptr;
        GListModel* const controllers =
            gtk_widget_observe_controllers(sb->GetHandle());
        for ( guint n = 0; n < g_list_model_get_n_items(controllers); n++ )
        {
            GObject* const c = G_OBJECT(g_list_model_get_item(controllers, n));
            if ( GTK_IS_GESTURE_CLICK(c) &&
                    gtk_event_controller_get_propagation_phase(
                        GTK_EVENT_CONTROLLER(c)) == GTK_PHASE_CAPTURE )
                gesture = GTK_GESTURE(c);
            g_object_unref(c);
        }
        g_object_unref(controllers);
        REQUIRE( gesture );

        GtkAdjustment* const adj =
            gtk_scrollbar_get_adjustment(GTK_SCROLLBAR(sb->GetHandle()));

        g_signal_emit_by_name(gesture, "pressed", 1, 1.0, 1.0);
        gtk_adjustment_set_value(adj, 50);
        g_signal_emit_by_name(gesture, "released", 1, 1.0, 1.0);
    };

    wxWindow* const parent = wxTheApp->GetTopWindow();

    // The control: left alone, the release does arrive. Without this the
    // case below would pass for a release that was never queued at all.
    {
        std::unique_ptr<wxScrollBar>
            sb(new wxScrollBar(parent, wxID_ANY));
        sb->SetScrollbar(0, 10, 100, 10);

        int releases = 0;
        sb->Bind(wxEVT_SCROLL_THUMBRELEASE,
                 [&releases](wxScrollEvent&) { releases++; });

        dragAndRelease(sb.get());
        CHECK( releases == 0 );
        CHECK( WaitFor("thumb release",
                       [&releases]() { return releases == 1; }) );
    }

    // Destroyed before the idle callback runs. Only valgrind or an address
    // sanitizer sees the freed window being read; elsewhere this at least
    // runs the callback against it.
    {
        wxScrollBar* const sb = new wxScrollBar(parent, wxID_ANY);
        sb->SetScrollbar(0, 10, 100, 10);

        dragAndRelease(sb);
        delete sb;

        YieldForAWhile();
    }
}

#endif // __WXGTK4__ && wxUSE_SCROLLBAR

# The port as a series of review-size patches

Upstream asked for this rather than one patch (#175):

> I don't have any experience with this, but could you please ask your LLM to
> create a series of PRs, with each one being of reasonable size? Maybe also ask
> it to rewrite Git history in case there were any later corrections that it
> would make sense to fold in earlier commits.
>
> Personally I'm not ready to merge a 50000 line patch without review but
> neither am I capable of actually reviewing it. Reviewing 10 5000 line PRs
> might be doable, however.

`build/tools/make-upstream-series.py` produces it, and can produce it again
after more work lands. What follows is what it produces today.

## What is not in it

`docs/` and `CLAUDE.md` -- 18,690 lines across 85 files -- are this fork's
working notes: design documents, probe programs, progress reports. They are
what the port was built with rather than part of it, and they are left out.
That alone takes the submission from 49k lines to 31k.

**The fork's own CI changes are left out too** (#112). Seven workflows carry
this branch in their `push` and `pull_request` filters, because upstream's
filters are `branches: [master]` and without that nothing here would ever be
built; `code_checks.yml` also runs this fork's commit-attribution check. None
of that means anything upstream. Each such place is delimited:

```yaml
    # Fork only, not for upstream: <why>
    # Upstream has: branches: [ master ]      # when the fork reformatted
    ...
    # End fork only.
```

and the generator removes the region, restoring the `Upstream has:` line
where there is one -- two of the seven had a one-line list rewritten into a
block to add the branch, so deleting our line alone would have left a
gratuitous reformatting in the patch. The check #112 asks for is that
`git grep "Fork only, not for upstream"` finds nothing in the series, and it
finds nothing.

What is *not* stripped, because it is a real contribution rather than local
scaffolding: the GTK4 build job in `ci.yml`, the installed-header check added
to `ci_cmake.yml`, the GTK4 invariants step, and
`check-gtk-min-versions` in `code_checks.yml`. Whether upstream wants a GTK4
job before the port lands is a question for them, and it is #106's.

## The split

| step | branch | files | + | − | what it is |
|---|---|---:|---:|---:|---|
| 1 | `01-shared` | 30 | 449 | 33 | the changes outside the GTK backend, as 27 commits |
| 2 | `02-private` | 21 | 1959 | 12 | private headers and the GTK+ 3 compatibility shim |
| 3 | `03-core` | 8 | 4616 | 300 | wxWindow, the event loop and the wxPizza container |
| 4 | `04-toplevel` | 9 | 1578 | 110 | top level windows, frames, dialogs and popups |
| 5 | `05-drawing` | 9 | 1415 | 37 | device contexts, the renderer and overlays |
| 6 | `06-menus` | 5 | 1834 | 87 | menus on GMenuModel and GAction |
| 7 | `07-text` | 10 | 1884 | 52 | text entry and text control |
| 8 | `08-items` | 12 | 2228 | 160 | item containers |
| 9 | `09-controls` | 42 | 3507 | 212 | the remaining controls |
| 10 | `10-dialogs` | 10 | 774 | 32 | the standard dialogs |
| 11 | `11-clipboard` | 4 | 1244 | 4 | clipboard and drag and drop |
| 12 | `12-a11y` | 2 | 1024 | 0 | accessibility |
| 13 | `13-taskbar` | 3 | 1227 | 43 | the taskbar icon and the status notifier |
| 14 | `14-webview` | 4 | 580 | 77 | wxWebView on WebKitGTK 6 |
| 15 | `15-rest` | 16 | 420 | 34 | the last of the backend |
| 16 | `16-tests` | 36 | 2942 | 123 | tests and samples |
| 17 | `17-build` | 19 | 1302 | 44 | the build system and the configure switch |
| 18 | `18-ci` | 10 | 2609 | 9 | a CI job for the new toolkit, and what it runs |

31,592 insertions across 250 files. The largest step is 4,616 lines and the
median is 1,500, which is the size the request asked for.

## Why this order

**The changes outside the GTK backend come first.** They are the only ones that
can affect Windows, macOS or Qt, they are the smallest group in the series, and
a reviewer should be able to see all of them before anything else. If step 1 is
acceptable, nothing after it can break another port.

**The CI job is last and separate**, because upstream may not want a GTK4 job
before the port itself, and because a reviewer should be able to take the port
and leave the CI or the other way round. Dropping step 18 drops the workflow
changes and the four scripts they run, and leaves the port whole.

**The build system comes second to last.** It is what lists the new source files and adds
the `--with-gtk=4` switch, so until it lands the existing GTK+ 2 and GTK+ 3
builds compile exactly as before: the new files are simply not built, and the
changes to existing files are all behind `#ifdef __WXGTK4__` or are shared
fixes. Putting it early breaks the build at step one, which is how the first
version of this script was found to be wrong -- `Makefile.in` referred to
`src/gtk/accessgtk.cpp` fourteen steps before that file existed.

Between those two, the order is dependency order: the private headers and the
compatibility shim, then the window and event plumbing everything else calls
into, then the subsystems.

## Step 1 is a series of commits, not one

Vadim asked for it after seeing the first pull request:

> a single PR doesn't have to consist of a single commit. The different
> changes here seem to be completely unrelated, so can you please ask the
> agent to split them in separate commits with the commit messages explaining
> *why* is the change being made (*not* what is being changed)?

He is right about what step 1 is: the rule that builds it is "everything
outside `src/gtk`", so what it collects have nothing in common beyond that.
There are 27 reasons in it -- five fixes that have nothing to do with GTK 4 at
all, eighteen changes that are conditional on it, and four that only document
what the toolkit can and cannot do -- and it is 27 commits, each one reason,
each message saying why rather than what.

That branch is therefore written by hand and not by the generator. The
generator still cuts the same content into a scratch branch and compares:
if the hand-written branch and the cut have drifted apart it stops and says
so, rather than silently replacing one with the other.

The same treatment is not planned for the other steps. Each of those is one
subsystem being moved to one new API, so the "why" is the same sentence for
every hunk in it, and splitting would produce commits that differ only in
which file they touch.

## What is checked before a step is committed

Two greps over the lines each step *adds*, because a cut is not read line by
line before it is pushed:

* anything that is fork-only scaffolding -- a leftover `Fork only, not for
  upstream` marker, or the AUI drag logging's `WXAUI_DRAGLOG` switch -- stops
  the cut;
* an issue reference of the form `see #123` is reported but does not stop it,
  because in upstream's tree that number points at an unrelated upstream
  issue and has to be rewritten by hand into whatever it was saying.

This exists because the first pull request went out carrying the
`WXAUI_DRAGLOG` logging and a comment saying to remove it "with the rest of
the fork-only changes". Nothing between writing that cut and pushing it
looked, so nothing found it. There are still `see #NNN` references in later
steps; they are the warning's list and have to go before those steps are
sent.

## What each step is, and is not

Each step takes the **final** state of its files from the port branch. So the
series has no intermediate states that were never tested -- every step is the
port's own code, and the last step *is* the port. What it is not is a history:
a reviewer following the series sees each subsystem once, in its finished form,
rather than the path that got there.

That is deliberate, and it is the half of the request this answers. The other
half -- "rewrite Git history in case there were any later corrections that it
would make sense to fold in earlier commits" -- is answered by construction:
there are no later corrections to fold in, because each file appears once.

## What it is based on

The latest cut, of 29 December, is on `083d5055` again: upstream master has
not moved since the previous cut. Vadim has since said that the series is to
go to master, so this one is meant for resubmission. It is cut from the port
after #295 plus the two cleanups that went with it, and differs from the
previous cut in three ways.

* **Upstream's 3.4 branch is mostly taken out.** The port merged 3.4 in
  #293, and six of its commits are not on master. Five are reverted in a
  scratch tip before cutting, so that the series applies to master and does
  not carry fixes upstream will merge from 3.4 itself. Two of those reverts
  conflicted, where the port wraps the code in `#ifdef __WXGTK4__`: the
  zero-size child in `wxPizza::size_allocate_child()` and
  `HasClientDecor()`. The GTK+ 3 half of each was set back to master's code.
  The sixth, 249e04b5f0 (the paint update region made of the clip's
  rectangles rather than their bounding box), stays in step 3: GTK4 takes
  the same path, and Window::RefreshRectsUpdateRegion fails under GTK4
  without it. When upstream merges 3.4 into master, the code is the same on
  both sides, though git may still leave it to be resolved by hand.
* **Step 1 is 28 commits again, but not the same ones.** The
  wxNativeEncodingInfo constructor is gone, because upstream now initialises
  the member in its declaration (9ca86176b7). The comment cleanups of #294
  are folded into the commits that wrote those comments. The change to
  `wxFindWindowAtPoint()` from #294 is a new commit.
* **The rest is the port as of #295**: the bug hunt (#291), the second
  review (#293, #294) and the style metric CSS (#295).

On the fork, if pushed, it is `upstream-series-20261229/*`. The split loses
nothing, and all 18 steps build under GTK+ 3 with
`build/tools/build-upstream-series.sh`.

The five fixes that were sent on their own before and are still missing
upstream are also cut on master, one branch each, so that they can be
reviewed without the series: the AUI capture release and the HandleOnScroll()
position (both also in step 1), the wxQt selection rectangle (also in step 1),
and the aui and taskbar sample fixes (also in step 16). The rest of the
first batch is in master, as the same patch or one of upstream's own.

The cut before is on `083d5055` (13 December), upstream master 140 commits
after the `9dae5ace16` cut. It is on the fork as `upstream-series-083d5055/*`
and was cut from the head of #290, i.e. the port merged with that base (#289)
plus the GTK 4 implementation of upstream's private accessibility API. The
26 commits of step 1 cherry-picked onto the new base unchanged. Two commits
were added, which makes 28: the HandleOnScroll() fix that stores the scroll
position it computed, and the declaration of the private accessibility
functions for GTK 4. The split loses nothing (the same `git diff` as below is
empty), and all 18 steps build under GTK+ 3 with
`build/tools/build-upstream-series.sh`.

The cuts before are described below, newest first.

The series starts at `73d90e3` (30 October), upstream master 161 commits
after 3.3.4. The port branch was merged with it first (#278), so this applies
to master as it stands. Four files conflicted in that merge; the resolutions
are in its commit message. A fifth broke without conflicting: upstream's grid
line colour calls a GTK+ 3 only style helper, and the GTK 4 build stopped.

On 73d90e3, step 1 rebased by hand without conflicts and lost one commit, the
wxPropertyGridManager relayout, which upstream now has. It is 26 commits.

The cut before, on `2f30400` (11 October, just after 3.3.4):
step 1 was rebased by hand onto that base, which it applied to unchanged.
What changed is the port since the previous cut. One commit was rewritten,
because the port no longer updates its menus from idle: GTK 4 menu bars now
send wxEVT_MENU_OPEN, so what is left of the change is not to look for
Ubuntu's global menu bar there. Four commits came in, for the shared halves of
fixes made in the port since: wxNativeEncodingInfo's missing constructor, the
wxQt selection rectangle, SetAccessibleName() working under GTK 4, and the
Cairo clip to several rectangles that crashes cairo when GSK replays it in
parts.

The cut before this one, on `fb2e182` (4 October), lost six commits from step
1 to wxWidgets/wxWidgets#26968 and one to a workaround the port dropped, and
gained the half of the AUI mouse capture fix that wxWidgets/wxWidgets#27025
did not take. The first cut, on `0820518` (1 September), lost four files from
step 1 the same way.

This cut is on the fork as `upstream-series-73d90e3/*`, beside the
previous ones' `upstream-series-3.3.4/*` and `upstream-series-next/*`.
`upstream-series/01-shared` is what wxWidgets/wxWidgets#26968 was opened from, so it is replaced only once
that is settled.

## What was verified

| | |
|---|---|
| the split loses nothing | `git diff upstream-series/18-ci <port> -- . ':!docs' ':!CLAUDE.md' ':!.claude' ':!.github' ':!<the three scripts below>'` is **empty** |
| step 1 keeps the existing build green | GTK+ 3, configured and built from a clean directory at that step: **rc=0** |
| **every step after it builds too** | all 18 under GTK+ 3, `build/tools/build-upstream-series.sh`: **0 errors** each, and **0 warnings** in steps 17 and 18, the two whose logs the script keeps |
| the series produces the port | the port's own CI on the tip this was cut from (the head of #278): the GTK4 jobs, GTK+ 3, Qt 5.15 and 6.10, MSW and macOS all **green** |
| the port passes on the new base | at the 73d90e3 merge (#278), from clean directories: GTK4 with `--enable-accessibility` **995 cases**, GTK+ 3 **972 cases**, all passing |
| and under a toolkit with no GTK in it | step by step **not rechecked** for this cut: no Qt here. It last held for steps 1 to 16; the port's Qt jobs above are green |

The row on every step replaces an argument that was wrong. It used to say
steps 2 to 15 did not need building because each is a subset of what step 16 contains and
step 16 is green -- true of the file *contents*, and no use, because a step is
also missing everything the later steps bring. `src/gtk/window.cpp` arrives in
step 3 and calls `wxGtkScrollbarGetAdjustment()`, which is declared in
`include/wx/gtk/private.h`; that header matched no rule and fell through to
step 15. **Steps 3 to 14 did not compile** -- twenty errors each, in the middle
of the series a reviewer is being asked to go through one at a time.

The rule now takes `private.h` as well as `private/`, and the check that found
it is `build/tools/build-upstream-series.sh`, so it can be repeated whenever
the split is regenerated. It builds each step incrementally on the one before,
which is what makes seventeen builds affordable; a clean build of the first and
the last is still worth doing on its own.


## One step does not build under Qt, and that is a real defect

Steps 1 to 16 build under Qt as well as under GTK+ 3, which is the useful
half: the shared changes in step 1 and everything guarded by `__WXGTK4__`
after it leave a toolkit with no GTK in it alone.

**Step 17 does not.** `make` stops with

```
No rule to make target 'corelib_dirdlgg.o'
```

from an empty build directory, so it is not a stale-build artefact. The cause
is in `Makefile.in`: `src/generic/dirdlgg.cpp` and `src/generic/filedlgg.cpp`
were added to `GTK_SRC` in `build/files`, which is right -- GTK4 uses the
generic folder and file choosers because its own do not reliably open -- but
the regenerated `Makefile.in` guards their **compile rules** with

```
@COND_TOOLKIT_GTK_TOOLKIT_VERSION_4_USE_GUI_1_WXUNIV_0@corelib_dirdlgg.o: ...
@COND_TOOLKIT_GTK_TOOLKIT_VERSION_3_...
@COND_TOOLKIT_GTK_TOOLKIT_VERSION_2_...
```

while listing the object in a list Qt also uses. GTK builds therefore work and
Qt cannot build at all. `monodll_filedlgg.o` is also listed twice in a row,
which points the same way: the file was already there for some toolkits and
was added again rather than regenerated.

This is the port's, not upstream's, and it is exactly what a per-toolkit run
of the series check is for. It has to be fixed before step 17 is offered.

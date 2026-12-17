#include "MainComponent.h"
#include "SetPlan.h"
#include <cmath>

namespace
{
const juce::Colour background { 0xff1a1817 }, panel { 0xff232120 }, line { 0xff3d3936 }, text { 0xffece7df },
                   muted { 0xffa39b90 }, amber { 0xffe6a15c }, selectedRow { 0xff433427 }, problemRed { 0xffff8f85 };

juce::Font font (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions ("Helvetica Neue", h, bold ? juce::Font::bold : juce::Font::plain));
}

constexpr int addMissingId = 9001, makePlanId = 9002, writePlanId = 9003, renamePlanId = 9004, writeOtherId = 9005;         // in the view menu

int planned (const std::vector<PerformanceSet>& sets)
{
    int n = 0;
    for (const auto& s : sets) n += (int) s.slots.size();
    return n;
}

// A small thumbs-down: cuff, palm and a thumb pointing down. Outlined when not filled.
void drawThumb (juce::Graphics& g, juce::Point<float> c, float s, bool filled = true)
{
    juce::Path p;
    p.addRoundedRectangle (c.x - s, c.y - 0.8f * s, 0.4f * s, 1.1f * s, 0.1f * s);
    p.addRoundedRectangle (c.x - 0.5f * s, c.y - 0.8f * s, 1.5f * s, 0.9f * s, 0.2f * s);
    p.addRoundedRectangle (c.x + 0.1f * s, c.y - 0.1f * s, 0.55f * s, 1.0f * s, 0.25f * s);
    if (filled) g.fillPath (p); else g.strokePath (p, juce::PathStrokeType (1.0f));
}

juce::String plural (int n, const juce::String& noun) { return juce::String (n) + " " + noun + (n == 1 ? "" : "s"); }
} // namespace

OneLookAndFeel::OneLookAndFeel()
    : juce::LookAndFeel_V4 (ColourScheme (background, panel, panel, line, text, selectedRow, text, amber, text))
{
    setDefaultSansSerifTypefaceName ("Helvetica Neue");
    setColour (juce::TextButton::buttonColourId, panel.brighter (0.06f));
    setColour (juce::ToggleButton::tickColourId, amber);
    setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::TableHeaderComponent::backgroundColourId, panel);
    setColour (juce::TableHeaderComponent::textColourId, muted);
    setColour (juce::TableHeaderComponent::outlineColourId, line);
    setColour (juce::TextEditor::highlightColourId, amber.withAlpha (0.35f));
    setColour (juce::TextEditor::focusedOutlineColourId, amber);
    setColour (juce::PropertyComponent::backgroundColourId, panel);
    setColour (juce::PropertyComponent::labelTextColourId, text);
    setColour (juce::TextPropertyComponent::backgroundColourId, background);
    setColour (juce::TextPropertyComponent::outlineColourId, line);
    setColour (juce::TextPropertyComponent::textColourId, text);
}

juce::Font OneLookAndFeel::getTextButtonFont (juce::TextButton&, int) { return font (14.0f); }

//==============================================================================
RowList::RowList()
{
    list.setRowHeight (23);
    list.setRowSelectedOnMouseDown (false);
    addAndMakeVisible (list);
}

void RowList::setRows (std::vector<Row> r, bool twoValues)
{
    rows = std::move (r);
    two = twoValues;
    list.updateContent();
    list.setVerticalPosition (0.0);
    list.repaint();
}

juce::String RowList::getNameForRow (int i)
{
    if (! juce::isPositiveAndBelow (i, getNumRows())) return {};
    const auto& r = rows[(size_t) i];
    return r.heading ? r.label : r.label + ": " + r.a + (two ? ", " + r.b : juce::String());
}

void RowList::paintListBoxItem (int i, juce::Graphics& g, int w, int h, bool)
{
    if (! juce::isPositiveAndBelow (i, getNumRows())) return;
    const auto& r = rows[(size_t) i];
    auto b = juce::Rectangle<int> (w, h).reduced (2, 0).withTrimmedRight (8);
    g.setColour (line.withAlpha (0.6f));
    g.drawHorizontalLine (h - 1, 0.0f, (float) w);
    const int value = two ? b.getWidth() * 27 / 100 : b.getWidth() / 2;
    auto right = b.removeFromRight (value), left = two ? b.removeFromRight (value) : juce::Rectangle<int>();
    g.setFont (font (13.5f, r.heading));
    g.setColour (r.heading ? amber : muted);
    g.drawText (r.label, r.heading && ! two ? b.getUnion (right) : b, juce::Justification::centredLeft);
    if (! r.heading) g.setColour (text);
    if (two) g.drawText (r.a, left.withTrimmedLeft (6), juce::Justification::centredRight);
    if (two || ! r.heading) g.drawText (two ? r.b : r.a, right.withTrimmedLeft (6), juce::Justification::centredRight);
}

//==============================================================================
struct SetGrid::Pad : juce::Button, juce::DragAndDropTarget
{
    Pad (SetGrid& g, int i) : Button ({}), owner (g), index (i) {}
    void mouseDown (const juce::MouseEvent& e) override
    {
        menu = e.mods.isPopupMenu();
        if (! menu) Button::mouseDown (e);
        else if (owner.editable && cell.name.isNotEmpty() && owner.onMenu) owner.onMenu (index);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (menu) return;
        if (owner.editable && cell.name.isNotEmpty() && e.getDistanceFromDragStart() > 6 && ! owner.isDragAndDropActive())
            owner.startDragging (index, this);
        Button::mouseDrag (e);
    }
    void mouseUp (const juce::MouseEvent& e) override { if (! menu) Button::mouseUp (e); }
    bool isInterestedInDragSource (const SourceDetails& d) override { return d.sourceComponent != this && dynamic_cast<Pad*> (d.sourceComponent.get()) != nullptr; }
    void itemDragEnter (const SourceDetails&) override { target = true; repaint(); }
    void itemDragExit (const SourceDetails&) override { target = false; repaint(); }
    void itemDropped (const SourceDetails& d) override
    {
        target = false;
        repaint();
        if (owner.onMove) owner.onMove (d.description, index);
    }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        const bool empty = cell.name.isEmpty();
        g.setColour (selected ? selectedRow : empty ? background : panel.brighter (over && cell.present ? 0.12f : 0.03f));
        g.fillRoundedRectangle (b, 4.0f);
        g.setColour (selected || target || hasKeyboardFocus (false) ? amber : line.withAlpha (empty ? 0.4f : 1.0f));
        g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.0f);
        if (empty) return;
        const float alpha = cell.present && cell.matches ? 1.0f : 0.3f;
        auto r = getLocalBounds().reduced (8, 6);
        if (cell.favorite)
        {
            juce::Path star;
            star.addStar ({ b.getRight() - 11.0f, b.getBottom() - 11.0f }, 5, 2.8f, 6.0f);
            g.setColour (amber.withMultipliedAlpha (alpha));
            g.fillPath (star);
        }
        if (cell.thumbsDown)
        {
            g.setColour (problemRed.withMultipliedAlpha (alpha));
            drawThumb (g, { b.getRight() - (cell.favorite ? 28.0f : 14.0f), b.getBottom() - 12.0f }, 5.5f);
        }
        g.setColour (muted.withMultipliedAlpha (alpha));
        g.setFont (font (11.0f));
        g.drawText (cell.category, r.removeFromBottom (13).withTrimmedRight ((cell.favorite ? 12 : 0) + (cell.thumbsDown ? 14 : 0)), juce::Justification::centredLeft);
        g.setColour (::text.withMultipliedAlpha (alpha));
        g.setFont (font (12.5f, true));
        g.drawFittedText (cell.name, r, juce::Justification::topLeft, juce::jmax (1, r.getHeight() / 14), 0.8f);
    }
    SetGrid& owner;
    const int index;
    Cell cell;
    bool selected = false, target = false, menu = false;
};

SetGrid::SetGrid()
{
    for (int i = 0; i < PerformanceSet::numSlots; ++i)
    {
        auto pad = std::make_unique<Pad> (*this, i);
        pad->onClick = [this, i, p = pad.get()]
        {
            if (! p->cell.present) return;
            current = i;
            if (onPick) onPick (i, juce::ModifierKeys::currentModifiers.isCommandDown());
        };
        addAndMakeVisible (*pad);
        pads.push_back (std::move (pad));
    }
}
SetGrid::~SetGrid() = default;

void SetGrid::setCells (std::vector<Cell> cells)
{
    for (size_t i = 0; i < pads.size(); ++i)
    {
        auto& p = *pads[i];
        p.cell = i < cells.size() ? cells[i] : Cell();
        const auto slot = PerformanceSet::slotName ((int) i);
        p.setTitle (slot + " " + (p.cell.name.isEmpty() ? juce::String ("empty") : p.cell.name));
        p.setTooltip (p.cell.name.isEmpty() ? juce::String()
                      : slot + " " + p.cell.name + (p.cell.present ? "" : " (no longer in the library)"));
        p.repaint();
    }
}

void SetGrid::setSelected (const juce::StringArray& ids)
{
    for (auto& p : pads) { p->selected = p->cell.present && ids.contains (p->cell.id); p->repaint(); }
}

bool SetGrid::keyPressed (const juce::KeyPress& k)
{
    using K = juce::KeyPress;
    const int step = k == K (K::rightKey) ? 1 : k == K (K::leftKey) ? -1 : k == K (K::downKey) ? 8 : k == K (K::upKey) ? -8 : 0;
    if (step == 0) return false;
    for (int i = current < 0 ? (step > 0 ? 0 : -1) : current + step; juce::isPositiveAndBelow (i, (int) pads.size()); i += step)
    {
        auto& p = *pads[(size_t) i];
        if (! p.cell.present || ! p.cell.matches) continue;
        current = i;
        p.grabKeyboardFocus();
        if (onPick) onPick (i, false);
        break;
    }
    return true;
}

juce::Rectangle<int> SetGrid::cellBounds (int i) const
{
    const auto area = getLocalBounds().withTrimmedLeft (26).withTrimmedTop (22).withTrimmedRight (6).withTrimmedBottom (6);
    const int col = i % 8, row = i / 8;
    const int x0 = area.getWidth() * col / 8, x1 = area.getWidth() * (col + 1) / 8;
    const int y0 = area.getHeight() * row / 8, y1 = area.getHeight() * (row + 1) / 8;
    return { area.getX() + x0, area.getY() + y0, x1 - x0, y1 - y0 };
}

StatsPanel::StatsPanel()
{
    for (auto* b : { &wholeBtn, &userSpaceBtn })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (4711);
        b->setMouseClickGrabsKeyboardFocus (false);
        b->onClick = [this] { if (onScope) onScope(); };
        addChildComponent (*b);
    }
    wholeBtn.setToggleState (true, juce::dontSendNotification);
    wholeBtn.setTooltip ("Count every preset in the library, including ones imported on their own");
    userSpaceBtn.setTooltip ("Count only the presets in the User Space you last imported");
}

void StatsPanel::set (Library::Stats s)
{
    stats = std::move (s);
    wholeBtn.setVisible (hasChoice());
    userSpaceBtn.setVisible (hasChoice());
    if (! hasChoice()) wholeBtn.setToggleState (true, juce::dontSendNotification);
    repaint();
}

void StatsPanel::resized()
{
    auto row = getLocalBounds().withTrimmedTop (56).removeFromTop (24);
    wholeBtn.setBounds (row.removeFromLeft (112));
    row.removeFromLeft (6);
    userSpaceBtn.setBounds (row.removeFromLeft (96));
}

void StatsPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    const int row = 22, labelWidth = 104, countWidth = 40;
    g.setColour (text);
    g.setFont (font (22.0f, true));
    g.drawText (juce::String (stats.presets) + (stats.presets == 1 ? " preset" : " presets"), r.removeFromTop (34), juce::Justification::centredLeft);
    g.setColour (muted);
    g.setFont (font (12.0f));
    const auto about = ! stats.scope.isEmpty() ? "in the User Space " + stats.scope
                     : hasChoice() ? juce::String (stats.inUserSpace) + " from " + stats.userSpaceFile + ", " + juce::String (stats.all - stats.inUserSpace) + " added on their own"
                     : "in the whole library";
    g.drawText (about, r.removeFromTop (18), juce::Justification::centredLeft);
    if (hasChoice()) r.removeFromTop (30);                                   // room for the two buttons

    const auto heading = [&] (const juce::String& t)
    {
        r.removeFromTop (12);
        g.setColour (amber);
        g.setFont (font (11.0f, true));
        g.drawText (t, r.removeFromTop (20), juce::Justification::centredLeft);
    };
    const auto entry = [&] (const juce::String& label, const juce::String& value)
    {
        auto a = r.removeFromTop (row);
        g.setColour (muted);
        g.setFont (font (12.5f));
        g.drawText (label, a, juce::Justification::centredLeft);
        g.setColour (text);
        g.drawText (value, a, juce::Justification::centredRight);
    };
    // One measure, so one hue. The count is printed at the end of each bar, so there is no axis or legend.
    const auto bars = [&] (const std::vector<std::pair<juce::String, int>>& rows)
    {
        int most = 1;
        for (const auto& [name, n] : rows) most = juce::jmax (most, n);
        for (const auto& [name, n] : rows)
        {
            auto a = r.removeFromTop (row);
            g.setColour (muted);
            g.setFont (font (12.0f));
            g.drawText (name, a.removeFromLeft (labelWidth), juce::Justification::centredLeft);
            g.setColour (text);
            g.setFont (font (12.5f));
            g.drawText (juce::String (n), a.removeFromRight (countWidth), juce::Justification::centredRight);
            auto track = a.withSizeKeepingCentre (a.getWidth() - 8, 6).toFloat();
            g.setColour (line.withAlpha (0.6f));
            g.fillRoundedRectangle (track, 3.0f);
            g.setColour (amber);
            g.fillRoundedRectangle (track.withWidth (juce::jmax (4.0f, track.getWidth() * (float) n / (float) most)), 3.0f);
        }
    };

    if (! stats.types.empty()) { heading ("TYPE"); bars (stats.types); }

    // Leave room for the sets and marks below; the smaller categories fold into one line
    const int below = (12 + 20) + (12 + 20 + row * 4) + (12 + 20 + row * 4) + 6;   // the category heading, then the two sections below
    const int fits = juce::jmax (3, (r.getHeight() - below) / row - 1);
    if (! stats.categories.empty())
    {
        heading ("CATEGORY");
        auto shown = stats.categories;
        int more = 0;
        if ((int) shown.size() > fits) { more = (int) shown.size() - fits; shown.resize ((size_t) fits); }
        bars (shown);
        if (more > 0)
        {
            g.setColour (muted);
            g.setFont (font (11.5f));
            g.drawText ("and " + juce::String (more) + " more", r.removeFromTop (row), juce::Justification::centredLeft);
        }
    }

    heading ("ON THE ONE");
    entry ("Performance Sets", juce::String (stats.setsUsed));
    entry ("Slots filled", juce::String (stats.slotsFilled) + " of " + juce::String (stats.setsUsed * PerformanceSet::numSlots));
    entry ("Presets in no set", juce::String (stats.presets - stats.inSets));
    if (stats.planned > 0) entry ("New sets planned", juce::String (stats.planned));

    heading ("MARKS");
    entry ("Favorites", juce::String (stats.favorites));
    entry ("Thumbs down", juce::String (stats.thumbsDown));
    entry ("Tagged", juce::String (stats.tagged));
    entry ("Share a sound with another", juce::String (stats.sameSound));
}

void SetGrid::resized() { for (int i = 0; i < (int) pads.size(); ++i) pads[(size_t) i]->setBounds (cellBounds (i)); }

void SetGrid::paint (juce::Graphics& g)
{
    g.setFont (font (13.0f, true));
    g.setColour (muted);
    for (int i = 0; i < 8; ++i)
    {
        g.drawText (juce::String (i + 1), cellBounds (i).withY (2).withHeight (20), juce::Justification::centred);
        g.drawText (juce::String::charToString ((juce::juce_wchar) ('A' + i)), cellBounds (i * 8).withX (4).withWidth (20), juce::Justification::centred);
    }
}

//==============================================================================
// Reads presets on a worker thread so a slow USB stick doesn't freeze the window.
class MainComponent::Importer : public juce::ThreadWithProgressWindow
{
public:
    Importer (MainComponent& m, juce::StringArray p)
        : ThreadWithProgressWindow ("Importing presets", true, true, 10000, "Stop", &m),
          owner (m), dir (m.library.presetsDir()), paths (std::move (p)), known (m.library.ids()) {}

    void run() override
    {
        result = Library::prepareImport (dir, paths, known,
                                         [this] (double p) { setProgress (p); return ! threadShouldExit(); });
    }
    void threadComplete (bool) override { owner.finishImport(); }   // deletes this
    Library::Import result;

private:
    MainComponent& owner;
    juce::File dir;
    juce::StringArray paths;
    std::set<juce::String> known;
};

// One editable value. Untouched fields are never written, so rounding can't alter them.
class MainComponent::EditField : public juce::TextPropertyComponent
{
public:
    EditField (const juce::String& label, const juce::String& initialText, std::string k, const m1p::Param* p = nullptr)
        : TextPropertyComponent (label, 200, false), key (std::move (k)), param (p), initial (initialText), current (initialText)
    {
        setPreferredHeight (27);
        refresh();
    }
    void setText (const juce::String& t) override { current = t; }
    juce::String getText() const override { return current; }
    bool changed() const { return current != initial; }

    double number() const
    {
        const auto t = current.trim().toStdString();
        char* end = nullptr;
        double v = std::strtod (t.c_str(), &end);
        const bool pitch = param->unit == m1p::Unit::pitch;
        const double lo = pitch ? m1p::pitchToHz (param->lo) : param->lo, hi = pitch ? m1p::pitchToHz (param->hi) : param->hi;
        if (t.empty() || end != t.c_str() + t.size() || ! (v >= lo - 1e-6 && v <= hi + 0.5))
            throw Library::Error ((juce::String (param->label) + " must be a number from " + juce::String (juce::roundToInt (std::ceil (lo)))
                                   + " to " + juce::String (juce::roundToInt (hi))).toStdString());
        return juce::jlimit (param->lo, param->hi, pitch ? m1p::hzToPitch (v) : v);
    }

    const std::string key;
    const m1p::Param* const param;

private:
    juce::String initial, current;
};

//==============================================================================
MainComponent::MainComponent (Library& l)
    : library (l), midi (l.presetsDir().getSiblingFile ("midi.json"))
{
    setLookAndFeel (&lnf);
    juce::LookAndFeel::setDefaultLookAndFeel (&lnf);     // for menus and message boxes

    for (auto* c : std::initializer_list<juce::Component*> { &search, &category, &mood, &favorites, &duplicates, &importBtn, &exportBtn,
             &removeBtn, &table, &hint, &title, &subtitle, &status, &editBtn, &saveBtn, &cancelBtn, &tagsLabel, &notesLabel, &tags, &notes,
             &rows, &editor, &view, &count, &grid, &summary, &port, &channel, &selectSetBtn, &favorite, &thumbsDown })
        addAndMakeVisible (c);

    search.setTextToShowWhenEmpty ("Search names, tags, notes and synths", muted);
    search.setTitle ("Search presets");
    search.setJustification (juce::Justification::centredLeft);
    search.setFont (font (15.0f));
    search.onTextChange = [this] { refilter(); };
    search.onEscapeKey = [this] { search.clear(); refilter(); };
    category.setTitle ("Category");
    mood.setTitle ("Mood");
    category.onChange = mood.onChange = favorites.onClick = duplicates.onClick = [this] { refilter(); };
    view.setTitle ("View");
    view.setTooltip ("Show all presets, or the slots of a Performance Set");
    view.onChange = [this] { viewChosen(); };
    grid.onMove = [this] (int from, int to) { movePlanned (from, to); };
    grid.onMenu = [this] (int slot) { planMenu (slot); };
    grid.onPick = [this] (int slot, bool add) { pick (slot, add); };
    port.setTitle ("MIDI port");
    port.setTooltip ("The MIDI port your Moog One is connected to. Selecting a preset calls it up on the One.");
    port.onChange = [this]
    {
        const auto list = midi.ports();
        const int i = port.getSelectedId() - 2;
        if (port.getSelectedId() == 1) midi.choose ({});
        else if (juce::isPositiveAndBelow (i, (int) list.size())) midi.choose (list[(size_t) i]);
        refreshPorts();
    };
    channel.setTitle ("MIDI channel");
    channel.setTooltip ("Must match MIDI In Channel in the One's settings");
    for (int c = 1; c <= 16; ++c) channel.addItem ("Ch " + juce::String (c), c);
    channel.onChange = [this] { midi.setChannel (channel.getSelectedId()); };
    selectSetBtn.setTooltip ("Sends Bank Select and Program Change 1 to make the One load the Performance Set shown");
    selectSetBtn.onClick = [this]
    {
        const auto& sets = library.sets();
        const bool written = showingPlan() && shown() != nullptr && shown()->onOne > 0;     // a new set that is on the One now
        if (! written && ! juce::isPositiveAndBelow (shownSet, (int) sets.size())) return;
        const int n = written ? shown()->onOne : sets[(size_t) shownSet].number;
        if (midi.selectSet (n)) { if (! written) lastSet = shownSet; say ("Sent Bank Select (MSB 0, LSB " + juce::String (n - 1) + ") and Program Change 1 to load Set " + juce::String (n) + " on the One."); }
        else say ("The MIDI port is not connected", true);
    };
    midi.onPortsChanged = [this] { refreshPorts(); };
    midi.onSent = [this] (int slot, bool sent)
    {
        const int n = expectedSetNumber();
        if (! sent) say ("The MIDI port is not connected", true);
        else if (n > 0) say ("Sent " + PerformanceSet::slotName (slot) + " to " + midi.chosen().name + ". The One needs Set " + juce::String (n) + " loaded.");
    };
    summary.onScope = [this] { refreshSummary(); };
    refreshPorts();
    favorite.setTooltip ("Press F to add or remove the selected preset");
    favorite.setMouseClickGrabsKeyboardFocus (false);    // so the arrow keys keep working
    favorite.onClick = [this] { toggleFavorite (shownId); };
    thumbsDown.setTooltip ("Press D to flag or unflag the selected preset for removal from a Performance Set");
    thumbsDown.setMouseClickGrabsKeyboardFocus (false);
    thumbsDown.onClick = [this] { toggleThumbsDown (shownId); };
    duplicates.setTooltip ("Show presets with the same sound under different names");
    importBtn.onClick = [this] { chooseImport(); };
    exportBtn.onClick = [this] { chooseExport(); };
    removeBtn.onClick = [this] { removeSelected(); };
    editBtn.onClick = [this] { beginEdit(); };
    saveBtn.onClick = [this]
    {
        // A field still being typed in commits when it loses focus, which JUCE reports asynchronously.
        saveBtn.grabKeyboardFocus();
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer (this)] { if (safe != nullptr) safe->saveEdit(); });
    };
    cancelBtn.onClick = [this] { showSelection(); };

    auto& header = table.getHeader();
    using H = juce::TableHeaderComponent;
    const int flags = H::visible | H::resizable | H::sortable;
    header.addColumn ("", colFavorite, 30, 30, 30, H::visible | H::sortable);
    header.addColumn ("", colThumb, 30, 30, 30, H::visible | H::sortable);
    header.addColumn ("Name", colName, 205, 100, -1, flags);
    header.addColumn ("Category", colCategory, 95, 50, -1, flags);
    header.addColumn ("Mood", colMood, 95, 50, -1, flags);
    header.addColumn ("Synths", colSynths, 160, 60, -1, flags);
    header.addColumn ("Tags", colTags, 80, 50, -1, flags);
    header.addColumn ("Slot", colSlot, 60, 40, -1, flags);
    header.setSortColumnId (colName, true);
    header.setStretchToFitActive (true);
    table.setMultipleSelectionEnabled (true);
    table.setRowHeight (26);
    table.setTitle ("Presets");

    hint.setJustificationType (juce::Justification::centred);
    hint.setColour (juce::Label::textColourId, muted);
    hint.setInterceptsMouseClicks (false, false);
    title.setFont (font (21.0f, true));
    title.setMinimumHorizontalScale (0.6f);
    for (auto* m : { &count, &subtitle, &tagsLabel, &notesLabel, &status }) { m->setFont (font (13.0f)); m->setColour (juce::Label::textColourId, muted); }
    subtitle.setJustificationType (juce::Justification::topLeft);
    tags.setJustification (juce::Justification::centredLeft);
    notes.setMultiLine (true);
    notes.setReturnKeyStartsNewLine (true);
    tags.setTitle ("Tags");
    notes.setTitle ("Notes");
    tags.onFocusLost = notes.onFocusLost = tags.onReturnKey = [this] { commitNotes(); };

    setWantsKeyboardFocus (true);
    setSize (1180, 760);
    refreshFilters();
    refilter();
    showSelection();
    if (library.warning().isNotEmpty()) say (library.warning(), true);
}

MainComponent::~MainComponent()
{
    importer.reset();
    commitNotes();
    table.setModel (nullptr);
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void MainComponent::say (const juce::String& message, bool problem)
{
    status.setColour (juce::Label::textColourId, problem ? problemRed : muted);
    status.setText (message, juce::sendNotificationAsync);
    status.setTooltip (message);
}

void MainComponent::attempt (const std::function<void()>& f)
{
    try { f(); } catch (const std::exception& e) { say (e.what(), true); }
}

//==============================================================================
void MainComponent::refreshFilters()
{
    auto fill = [this] (juce::ComboBox& box, const juce::String& all, juce::String Entry::* field)
    {
        const auto previous = box.getSelectedId() > 1 ? box.getText() : juce::String();
        std::set<juce::String> values;
        for (const auto& [id, e] : library.entries()) if ((e.*field).isNotEmpty()) values.insert (e.*field);
        box.clear (juce::dontSendNotification);
        box.addItem (all, 1);
        int id = 1, chosen = 1;
        for (const auto& v : values) { box.addItem (v, ++id); if (v == previous) chosen = id; }
        box.setSelectedId (chosen, juce::dontSendNotification);
    };
    fill (category, "All categories", &Entry::category);
    fill (mood, "All moods", &Entry::mood);

    view.clear (juce::dontSendNotification);
    view.addItem ("All presets", 1);
    int id = 2;
    for (const auto& s : library.sets()) view.addItem ("Set " + juce::String (s.number) + ": " + s.name, id++);
    if (! library.entries().empty())
    {
        view.addSeparator();
        view.addSectionHeading ("New sets, not on the One yet");
        id = planBase + 2;
        for (const auto& s : library.plan()) view.addItem ("New " + juce::String (s.number) + ": " + s.name, id++);
        if (const int n = library.plan().empty() ? 0 : planned (setplan::missing (library.plan(), library.entries())); n > 0)
            view.addItem ("Add " + plural (n, "preset") + " not in a new set", addMissingId);
        if (! library.plan().empty()) view.addItem ("Rename the open new set...", renamePlanId);
        if (! library.plan().empty())
        {
            view.addItem ("Write the new sets into a User Space...", writePlanId);
            view.addItem ("Write them using a different User Space...", writeOtherId);
        }
        view.addItem (library.plan().empty() ? "Make new sets by sound" : "Start the new sets over...", makePlanId);
    }
    if (shown() == nullptr) shownSet = -1;
    view.setSelectedId (shownSet + 2, juce::dontSendNotification);
}

void MainComponent::refilter()
{
    const juce::ScopedValueSetter<bool> notByHand (quiet, true);
    const auto keep = tableIds();
    const auto words = juce::StringArray::fromTokens (search.getText(), true);
    std::map<juce::String, int> counts;
    if (duplicates.getToggleState()) for (const auto& [id, e] : library.entries()) ++counts[e.sound];

    std::vector<const Entry*> found;
    for (const auto& [id, e] : library.entries())
    {
        if (category.getSelectedId() > 1 && e.category != category.getText()) continue;
        if (mood.getSelectedId() > 1 && e.mood != mood.getText()) continue;
        if (favorites.getToggleState() && ! e.favorite) continue;
        if (duplicates.getToggleState() && counts[e.sound] < 2) continue;
        const auto all = juce::StringArray { e.name, e.category, e.mood, e.group, e.comment, e.notes, e.tags.joinIntoString (" "),
                                             e.synthNames(), library.slotsOf (e.id).joinIntoString (" ") }.joinIntoString ("\n");
        if (std::all_of (words.begin(), words.end(), [&] (const juce::String& w) { return w.trim().isEmpty() || all.containsIgnoreCase (w); }))
            found.push_back (&e);
    }

    auto compare = [this] (const Entry& a, const Entry& b)
    {
        switch (sortColumn)
        {
            case colFavorite: return (int) b.favorite - (int) a.favorite;
            case colThumb:    return (int) b.thumbsDown - (int) a.thumbsDown;
            case colCategory: return a.category.compareIgnoreCase (b.category);
            case colMood:     return a.mood.compareIgnoreCase (b.mood);
            case colSynths:   return a.synthNames().compareIgnoreCase (b.synthNames());
            case colTags:     return a.tags.joinIntoString (",").compareIgnoreCase (b.tags.joinIntoString (","));
            case colSlot:
            {
                const auto x = library.slotsOf (a.id), y = library.slotsOf (b.id);
                if (x.isEmpty() != y.isEmpty()) return x.isEmpty() ? 1 : -1;       // unassigned presets last
                return x.joinIntoString (",").compareNatural (y.joinIntoString (","));
            }
            default:          return 0;
        }
    };
    std::sort (found.begin(), found.end(), [&] (const Entry* a, const Entry* b)
    {
        if (duplicates.getToggleState() && a->sound != b->sound) return a->sound < b->sound;   // keep matches together
        int c = compare (*a, *b);
        if (c == 0) c = a->name.compareNatural (b->name);
        if (c == 0) return a->id < b->id;
        return sortForwards ? c < 0 : c > 0;
    });

    visible.clear();
    for (const auto* e : found) visible.push_back (e->id);
    table.updateContent();
    selectIds (keep);
    table.repaint();

    hint.setText (library.entries().empty()
                      ? "Your library is empty.\n\nOn the Moog One, export All Data (User Space) to a USB stick.\nThen drop the file here, or choose Import."
                      : "No presets match.", juce::dontSendNotification);
    refreshSummary();
    summary.setVisible (mode == Mode::empty && ! library.entries().empty());
    const int total = (int) library.entries().size(), shown = (int) visible.size();
    count.setText (total == shown ? plural (total, "preset") : juce::String (shown) + " of " + plural (total, "preset"), juce::dontSendNotification);
    updateGrid();
}

void MainComponent::refreshSummary() { summary.set (library.stats (summary.userSpaceOnly())); }

void MainComponent::clearFilters()
{
    search.clear();
    category.setSelectedId (1, juce::dontSendNotification);
    mood.setSelectedId (1, juce::dontSendNotification);
    favorites.setToggleState (false, juce::dontSendNotification);
    duplicates.setToggleState (false, juce::dontSendNotification);
    refilter();
}

void MainComponent::updateGrid()
{
    const auto* set = shown();
    const bool showing = set != nullptr;
    grid.setVisible (showing);
    selectSetBtn.setVisible (showing && (! showingPlan() || set->onOne > 0));
    table.setVisible (! showing);
    hint.setVisible (! showing && visible.empty());
    grid.editable = showingPlan();
    if (! showing) return;
    if (showingPlan()) count.setText (juce::String (set->slots.size()) + " of 64 slots. Drag to rearrange, right-click to move", juce::dontSendNotification);

    const std::set<juce::String> matching (visible.begin(), visible.end());
    std::vector<SetGrid::Cell> cells ((size_t) PerformanceSet::numSlots);
    for (const auto& [index, slot] : set->slots)
    {
        const auto* e = library.find (slot.id);
        cells[(size_t) index] = { slot.id, slot.name, e ? e->category : juce::String(), e != nullptr,
                                  matching.count (slot.id) > 0, e != nullptr && e->favorite, e != nullptr && e->thumbsDown };
    }
    grid.setCells (std::move (cells));
    grid.setSelected (gridSelection);
}

void MainComponent::showSet (int index)
{
    shownSet = index;
    if (shown() == nullptr) shownSet = -1;
    if (shownSet >= 0 && ! showingPlan()) lastSet = shownSet;
    view.setSelectedId (shownSet + 2, juce::dontSendNotification);
    gridSelection.clear();
    refilter();
    selectionChanged();
}

const PerformanceSet* MainComponent::shown() const
{
    const auto& sets = showingPlan() ? library.plan() : library.sets();
    const int i = showingPlan() ? shownSet - planBase : shownSet;
    return juce::isPositiveAndBelow (i, (int) sets.size()) ? &sets[(size_t) i] : nullptr;
}

void MainComponent::viewChosen()
{
    const int id = view.getSelectedId();
    if (id != addMissingId && id != makePlanId && id != writePlanId && id != renamePlanId && id != writeOtherId) { showSet (id - 2); return; }
    view.setSelectedId (shownSet + 2, juce::dontSendNotification);
    if (id == writePlanId || id == writeOtherId) { chooseWriteUserSpace (id == writeOtherId); return; }
    if (id == renamePlanId) { renameOpenSet(); return; }
    if (id == makePlanId)
    {
        if (library.plan().empty()) { makePlan(); return; }
        question = juce::AlertWindow::showScopedAsync (
            juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                .withTitle ("Start the new sets over?")
                .withMessage ("Presets you moved go back to where OneLib put them. Favorites are kept. Nothing changes on the Moog One.")
                .withButton ("Start over").withButton ("Cancel").withAssociatedComponent (this),
            [this] (int result) { if (result == 1) makePlan(); });
        return;
    }
    attempt ([&]
    {
        auto plan = library.plan();
        const int first = (int) plan.size();
        for (auto& s : setplan::missing (plan, library.entries())) plan.push_back (s);
        library.setPlan (std::move (plan));
        refreshFilters();
        showSet (planBase + first);
    });
}

void MainComponent::makePlan()
{
    attempt ([&]
    {
        library.setPlan (setplan::build (library.entries()));
        refreshFilters();
        showSet (planBase);
        say ("Made " + plural ((int) library.plan().size(), "new set") + ". They are only in OneLib for now.");
    });
}

void MainComponent::movePlanned (int from, int to)
{
    if (! showingPlan() || shown() == nullptr || from == to) return;
    attempt ([&]
    {
        auto plan = library.plan();
        auto& slots = plan[(size_t) (shownSet - planBase)].slots;
        const auto a = slots.find (from), b = slots.find (to);
        if (a == slots.end()) return;
        const auto moved = a->second;
        if (b != slots.end()) a->second = b->second; else slots.erase (a);
        slots[to] = moved;
        library.setPlan (std::move (plan));
        updateGrid();
    });
}

void MainComponent::sendToPlanned (int slot, int target)
{
    if (! showingPlan() || shown() == nullptr) return;
    attempt ([&]
    {
        auto plan = library.plan();
        auto& from = plan[(size_t) (shownSet - planBase)].slots;
        const auto it = from.find (slot);
        if (it == from.end()) return;
        const auto moved = it->second;
        juce::String message = "Took " + moved.name + " out of this set";
        if (juce::isPositiveAndBelow (target, (int) plan.size()))
        {
            auto& to = plan[(size_t) target];
            const int free = setplan::freeSlot (to);
            if (free < 0) throw Library::Error ((to.name + " is full").toStdString());
            to.slots[free] = moved;
            message = "Moved " + moved.name + " to " + to.name + ", slot " + PerformanceSet::slotName (free);
        }
        from.erase (slot);
        library.setPlan (std::move (plan));
        gridSelection.clear();
        refreshFilters();
        updateGrid();
        selectionChanged();
        say (message);
    });
}

void MainComponent::planMenu (int slot)
{
    const auto* set = shown();
    if (! showingPlan() || set == nullptr) return;
    juce::PopupMenu menu;
    if (set->name == setplan::favoritesName)                 // follows the stars
    {
        const auto id = set->slots.at (slot).id;
        menu.addItem ("Remove from favorites", [this, id] { toggleFavorite (id); });
    }
    else
    {
        menu.addSectionHeader ("Move " + set->slots.at (slot).name + " to");
        for (int i = 0; i < (int) library.plan().size(); ++i)
            if (const auto& s = library.plan()[(size_t) i]; i != shownSet - planBase && s.name != setplan::favoritesName)
                menu.addItem (s.name, setplan::freeSlot (s) >= 0, false, [this, slot, i] { sendToPlanned (slot, i); });
        menu.addSeparator();
        menu.addItem ("Take out of the new sets", [this, slot] { sendToPlanned (slot, -1); });
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition().withDeletionCheck (*this));
}

void MainComponent::pick (int slot, bool addToSelection)
{
    if (shown() == nullptr) return;
    const auto& slots = shown()->slots;
    const auto it = slots.find (slot);
    if (it == slots.end()) return;
    const auto id = it->second.id;
    if (! addToSelection) gridSelection = { id };
    else if (gridSelection.contains (id)) gridSelection.removeString (id);
    else gridSelection.add (id);
    grid.setSelected (gridSelection);
    selectionChanged();
    // A new set is on the One once it has been written into a User Space. Until then, look the preset up in the set that is loaded
    if (! addToSelection) audition (showingPlan() && shown()->onOne == 0 ? -1 : slot);
}

int MainComponent::expectedSetNumber() const
{
    if (showingPlan() && shown() != nullptr && shown()->onOne > 0) return shown()->onOne;
    const int s = liveSet();
    return s >= 0 ? library.sets()[(size_t) s].number : 0;
}

int MainComponent::liveSet() const
{
    const auto& sets = library.sets();
    if (juce::isPositiveAndBelow (lastSet, (int) sets.size())) return lastSet;
    for (int i = 0; i < (int) sets.size(); ++i) if (! sets[(size_t) i].slots.empty()) return i;
    return -1;
}

void MainComponent::audition (int slot)
{
    const auto ids = selectedIds();
    if (midi.chosen().id.isEmpty() || mode == Mode::edit || ids.size() != 1) return;
    const int s = liveSet();
    if (slot < 0 && s >= 0)
        for (const auto& [index, where] : library.sets()[(size_t) s].slots) if (where.id == ids[0]) { slot = index; break; }
    if (slot >= 0) midi.callUp (slot);
    else if (showingPlan()) say (library.find (ids[0])->name + " is in a new set that isn't on the One yet, so it can't be called up. Write the new sets into a User Space and load it on the One first");
    else say (library.find (ids[0])->name + (s < 0 ? juce::String (" is not in a Performance Set")
                                                   : " is not in Set " + juce::String (library.sets()[(size_t) s].number))
              + ", so it can't be called up over MIDI");
}

void MainComponent::refreshPorts()
{
    port.clear (juce::dontSendNotification);
    port.addItem ("MIDI off", 1);
    int id = 2, selected = 1;
    for (const auto& p : midi.ports())
    {
        if (midi.connected() && p.id == midi.chosen().id) selected = id;
        port.addItem (p.name, id++);
    }
    if (! midi.connected() && midi.chosen().id.isNotEmpty())
    {
        port.addItem (midi.chosen().name + " (not connected)", id);
        selected = id;
    }
    port.setSelectedId (selected, juce::dontSendNotification);
    channel.setSelectedId (midi.channel(), juce::dontSendNotification);
    channel.setEnabled (selected > 1);
    selectSetBtn.setEnabled (selected > 1);
}

juce::StringArray MainComponent::selectedIds() const { return shownSet >= 0 ? gridSelection : tableIds(); }

juce::StringArray MainComponent::tableIds() const
{
    juce::StringArray ids;
    const auto set = table.getSelectedRows();
    for (int i = 0; i < set.size(); ++i)
        if (juce::isPositiveAndBelow (set[i], (int) visible.size())) ids.add (visible[(size_t) set[i]]);
    return ids;
}

void MainComponent::selectIds (const juce::StringArray& ids)
{
    juce::SparseSet<int> set;
    for (int i = 0; i < (int) visible.size(); ++i) if (ids.contains (visible[(size_t) i])) set.addRange ({ i, i + 1 });
    table.setSelectedRows (set, juce::dontSendNotification);
    if (! set.isEmpty()) table.scrollToEnsureRowIsOnscreen (set[0]);
    if (tableIds() != ids) selectedRowsChanged (0);       // something selected was filtered out
}

void MainComponent::select (const juce::StringArray& names)
{
    juce::StringArray ids;
    for (const auto& id : visible) if (names.contains (library.find (id)->name)) ids.add (id);
    if (shownSet >= 0) { gridSelection = ids; grid.setSelected (ids); }
    else selectIds (ids);
    showSelection();
}

void MainComponent::selectedRowsChanged (int) 
{
    if (shownSet >= 0) return;
    selectionChanged();
    if (! quiet) audition();
}

void MainComponent::selectionChanged()
{
    if (mode == Mode::edit)                                  // don't lose an edit to a stray click
    {
        const bool touched = std::any_of (fields.begin(), fields.end(), [] (auto* f) { return f->changed(); });
        if (touched) { say ("Save or cancel the copy you are editing first", true); return; }
    }
    showSelection();
}

void MainComponent::sortOrderChanged (int column, bool forwards)
{
    sortColumn = column;
    sortForwards = forwards;
    refilter();
}

//==============================================================================
void MainComponent::showSelection()
{
    commitNotes();
    const auto ids = selectedIds();
    exportBtn.setEnabled (! ids.isEmpty());
    removeBtn.setEnabled (! ids.isEmpty());
    exportBtn.setButtonText (ids.size() > 1 ? "Export " + juce::String (ids.size()) + "..." : juce::String ("Export..."));
    shownId = {};

    attempt ([&]
    {
        if (ids.size() == 1)
        {
            const auto& e = *library.find (ids[0]);
            const auto p = library.preset (e.id);
            std::vector<RowList::Row> out;
            for (int s = 1; s <= 3; ++s)
            {
                if (! e.synths[(size_t) s - 1].enabled) continue;
                juce::String section;
                for (const auto& q : m1p::params())
                {
                    const auto raw = p.raw (m1p::paramKey (s, q));
                    if (! raw) continue;
                    if (section != q.section)
                    {
                        section = q.section;
                        out.push_back ({ "Synth " + juce::String (s) + " " + e.synths[(size_t) s - 1].name + ": " + section, {}, {}, true });
                    }
                    out.push_back ({ q.label, m1p::display (raw, q.unit), {} });
                }
            }
            rows.setRows (std::move (out), false);
            title.setText (e.name.isEmpty() ? "(unnamed)" : e.name, juce::dontSendNotification);
            juce::StringArray about { e.category, e.mood, e.group };
            about.removeEmptyStrings();
            juce::StringArray lines { about.joinIntoString (", ") };
            lines.add (e.comment.trim().replaceCharacters ("\r\n", "  "));
            if (const auto where = library.slotsOf (e.id); ! where.isEmpty()) lines.add ("On the One at " + where.joinIntoString (", "));
            if (const auto same = library.duplicatesOf (e); ! same.isEmpty()) lines.add ("Same sound as " + same.joinIntoString (", "));
            lines.removeEmptyStrings();
            subtitle.setText (lines.joinIntoString ("\n"), juce::dontSendNotification);
            tags.setText (e.tags.joinIntoString (", "), false);
            notes.setText (e.notes, false);
            favorite.setToggleState (e.favorite, juce::dontSendNotification);
            thumbsDown.setToggleState (e.thumbsDown, juce::dontSendNotification);
            shownId = e.id;
            setMode (Mode::view);
        }
        else if (ids.size() == 2)
        {
            const auto &a = *library.find (ids[0]), &b = *library.find (ids[1]);
            const auto changes = m1p::Preset::diff (library.preset (a.id), library.preset (b.id));
            std::vector<RowList::Row> known { { "Parameter", a.name, b.name, true } }, other;
            for (const auto& c : changes)
            {
                if (const auto k = m1p::findParam (c.key))
                    known.push_back ({ "Synth " + juce::String (k->synth) + " " + k->param->section + ": " + k->param->label,
                                       m1p::display (c.a, k->param->unit), m1p::display (c.b, k->param->unit) });
                else other.push_back ({ c.key.rfind ("/meta/", 0) == 0 ? "Label: " + c.key.substr (6) : c.key, m1p::display (c.a, m1p::Unit::plain), m1p::display (c.b, m1p::Unit::plain) });
            }
            if (! other.empty()) known.push_back ({ "Other differences", {}, {}, true });
            known.insert (known.end(), other.begin(), other.end());
            rows.setRows (std::move (known), true);
            title.setText (plural ((int) changes.size(), "difference"), juce::dontSendNotification);
            subtitle.setText ("Between " + a.name + " and " + b.name, juce::dontSendNotification);
            setMode (Mode::compare);
        }
        else
        {
            title.setText (ids.isEmpty() ? juce::String() : plural (ids.size(), "preset") + " selected", juce::dontSendNotification);
            subtitle.setText (ids.isEmpty() ? "Select a preset to see its settings, or two to compare them." : "", juce::dontSendNotification);
            refreshSummary();
            setMode (Mode::empty);
        }
    });
}

void MainComponent::setMode (Mode m)
{
    mode = m;
    for (auto* c : std::initializer_list<juce::Component*> { &editBtn, &favorite, &thumbsDown, &tagsLabel, &tags, &notesLabel, &notes }) c->setVisible (m == Mode::view);
    for (auto* c : std::initializer_list<juce::Component*> { &saveBtn, &cancelBtn, &editor }) c->setVisible (m == Mode::edit);
    rows.setVisible (m == Mode::view || m == Mode::compare);
    summary.setVisible (m == Mode::empty && ! library.entries().empty());
    if (m != Mode::edit) { fields.clear(); editor.clear(); }
    resized();
}

void MainComponent::commitNotes()
{
    const auto* e = library.find (shownId);
    if (mode != Mode::view || e == nullptr) return;
    if (tags.getText() == e->tags.joinIntoString (", ") && notes.getText() == e->notes) return;
    attempt ([&]
    {
        library.annotate (e->id, e->favorite, e->thumbsDown, tags.getText(), notes.getText());
        tags.setText (e->tags.joinIntoString (", "), false);
        table.repaint();
    });
}

void MainComponent::toggleThumbsDown (const juce::String& id)
{
    commitNotes();
    if (const auto* e = library.find (id))
        attempt ([&] { library.annotate (id, e->favorite, ! e->thumbsDown, e->tags.joinIntoString (","), e->notes); refilter(); });
    if (const auto* e = library.find (id); e != nullptr && id == shownId) thumbsDown.setToggleState (e->thumbsDown, juce::dontSendNotification);
    updateGrid();
}

void MainComponent::toggleFavorite (const juce::String& id)
{
    commitNotes();
    if (const auto* e = library.find (id))
        attempt ([&] { library.annotate (id, ! e->favorite, e->thumbsDown, e->tags.joinIntoString (","), e->notes); refilter(); });
    if (const auto* e = library.find (id); e != nullptr && id == shownId) favorite.setToggleState (e->favorite, juce::dontSendNotification);
}

//==============================================================================
void MainComponent::beginEdit()
{
    commitNotes();
    const auto* e = library.find (shownId);
    if (e == nullptr) return;
    attempt ([&]
    {
        const auto p = library.preset (e->id);
        fields.clear();
        editor.clear();
        auto add = [this] (juce::Array<juce::PropertyComponent*>& section, EditField* f) { section.add (f); fields.push_back (f); };

        juce::Array<juce::PropertyComponent*> labels;
        for (const auto& [label, key, value] : std::initializer_list<std::tuple<const char*, const char*, juce::String>> {
                 { "Name", "name", e->name }, { "Category", "category", e->category }, { "Mood", "mood", e->mood },
                 { "Group", "group", e->group }, { "Comment", "comment", e->comment.trim() } })
            add (labels, new EditField (label, value, key));
        editor.addSection ("Preset", labels);

        for (int s = 1; s <= 3; ++s)
        {
            if (! e->synths[(size_t) s - 1].enabled) continue;
            juce::Array<juce::PropertyComponent*> section;
            for (const auto& q : m1p::params())
            {
                const auto key = m1p::paramKey (s, q);
                if (! q.editable() || ! p.has (key)) continue;
                const double v = p.number (key);
                const bool pitch = q.unit == m1p::Unit::pitch;
                add (section, new EditField (juce::String (q.label) + (pitch ? " (Hz)" : ""),
                                             pitch ? juce::String (m1p::pitchToHz (v), 1) : juce::String (v, 4), key, &q));
            }
            editor.addSection ("Synth " + juce::String (s) + " " + e->synths[(size_t) s - 1].name, section);
        }
        title.setText ("Copy of " + e->name, juce::dontSendNotification);
        subtitle.setText ("Give the copy its own name. The original stays unchanged.", juce::dontSendNotification);
        setMode (Mode::edit);
    });
}

void MainComponent::saveEdit()
{
    if (mode != Mode::edit) return;
    attempt ([&]
    {
        std::map<std::string, juce::String> meta;
        std::map<std::string, double> values;
        for (const auto* f : fields)
        {
            if (! f->changed()) continue;
            if (f->param != nullptr) values[f->key] = f->number();
            else meta[f->key] = f->getText();
        }
        const auto id = library.saveCopy (shownId, meta, values);
        setMode (Mode::empty);
        showSet (-1);
        refreshFilters();
        clearFilters();                                      // make sure the new preset is visible
        selectIds ({ id });
        showSelection();
        say ("Saved " + library.find (id)->name + " as a new preset");
    });
}

//==============================================================================
void MainComponent::importPaths (const juce::StringArray& paths)
{
    if (importer != nullptr) return;
    if (mode == Mode::edit) { say ("Save or cancel the copy you are editing first", true); return; }
    commitNotes();
    importer = std::make_unique<Importer> (*this, paths);
    importer->launchThread();
}

void MainComponent::finishImport()
{
    const auto done = std::move (importer);
    const auto& r = done->result;
    attempt ([&]
    {
        const bool first = library.entries().empty();
        library.commit (r);
        refreshFilters();
        refilter();
        if (! first && ! r.added.empty())                    // show what's new, ready to tag or export
        {
            clearFilters();
            showSet (-1);
            juce::StringArray ids;
            for (const auto& e : r.added) ids.add (e.id);
            const juce::ScopedValueSetter<bool> notByHand (quiet, true);
            selectIds (ids);
            showSelection();
        }
        if (r.found == 0 && r.failed.empty()) { say ("No Moog One presets or User Spaces (.m1p or .m1u files) found there", true); return; }
        auto m = "Added " + plural ((int) r.added.size(), "preset") + ", already had " + juce::String (r.alreadyHad);
        if (r.sets) m << ", read " << plural ((int) r.sets->size(), "performance set");
        if (r.cancelled) m << ". Stopped early";
        if (! r.failed.empty())
            m << ". " << plural ((int) r.failed.size(), "file") << " could not be read, first: " << r.failed[0].first << " (" << r.failed[0].second << ")";
        say (m, ! r.failed.empty());
    });
}

void MainComponent::chooseImport()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a USB stick, folder or presets", juce::File ("/Volumes"), "*.m1p;*.m1u");
    using F = juce::FileBrowserComponent;
    chooser->launchAsync (F::openMode | F::canSelectFiles | F::canSelectDirectories | F::canSelectMultipleItems,
                          [this] (const juce::FileChooser& c)
    {
        juce::StringArray paths;
        for (const auto& f : c.getResults()) paths.add (f.getFullPathName());
        if (! paths.isEmpty()) importPaths (paths);
    });
}

void MainComponent::chooseExport()
{
    const auto ids = selectedIds();
    chooser = std::make_unique<juce::FileChooser> ("Choose where to export", juce::File ("/Volumes"));
    using F = juce::FileBrowserComponent;
    chooser->launchAsync (F::openMode | F::canSelectDirectories, [this, ids] (const juce::FileChooser& c)
    {
        const auto folder = c.getResult();
        if (folder == juce::File()) return;
        attempt ([&] { say ("Exported " + plural (library.exportTo (ids, folder).size(), "preset") + " to " + folder.getFullPathName()); });
    });
}

void MainComponent::chooseWriteUserSpace (bool pickOne)
{
    const auto remembered = library.rememberedUserSpace();
    if (! pickOne && remembered.existsAsFile()) { nameAndWriteUserSpace (remembered); return; }
    if (! pickOne && remembered != juce::File()) say (remembered.getFileName() + " is not available (is the stick in?). Choose a User Space to work from", true);
    chooser = std::make_unique<juce::FileChooser> ("Choose the User Space from your Moog One to add the new sets to", juce::File ("/Volumes"), "*.m1u");
    using F = juce::FileBrowserComponent;
    chooser->launchAsync (F::openMode | F::canSelectFiles, [this] (const juce::FileChooser& c)
    {
        if (c.getResult() != juce::File()) nameAndWriteUserSpace (c.getResult());
    });
}

void MainComponent::nameAndWriteUserSpace (const juce::File& original)
{
    chooser = std::make_unique<juce::FileChooser> ("Name the new User Space (made from " + original.getFileName() + ")",
                                                   Library::suggestedUserSpaceFile (original), "*.m1u");
    using F = juce::FileBrowserComponent;
    chooser->launchAsync (F::saveMode | F::canSelectFiles | F::warnAboutOverwriting, [this, original] (const juce::FileChooser& named)
    {
        const auto target = named.getResult();
        if (target == juce::File()) return;
        attempt ([&]
        {
            AddedSets added;
            const auto file = library.writeUserSpaceWithPlan (original, target, added);
            library.rememberUserSpace (original);
            auto m = "Wrote " + file.getFileName() + ": " + plural (added.sets, "new set") + " (" + added.names.joinIntoString (", ") + ")";
            if (added.presetsAdded > 0) m << ", " << plural (added.presetsAdded, "preset") << " added";
            m << ". " << added.checks << " checks passed";
            if (added.missing > 0 || added.clashes > 0)
            {
                m << ". Left empty: ";
                juce::StringArray why;
                if (added.clashes > 0) why.add (plural (added.clashes, "slot") + " whose preset has the same name as a different one already there");
                if (added.missing > 0) why.add (plural (added.missing, "slot") + " not in that User Space");
                m << why.joinIntoString (", ");
            }
            say (m + ". Importing it on the One replaces everything on it, so export a backup first. Remove the USB stick before restarting. The first restart afterwards may be slow, so give it a good while before you power cycle.");
        });
    });
}

void MainComponent::renameOpenSet()
{
    const auto* set = shown();
    if (! showingPlan() || set == nullptr) { say ("Open one of the new sets first, then rename it", true); return; }
    const int index = shownSet - planBase;
    auto* w = new juce::AlertWindow ("Rename " + set->name, "The name the One shows for this Performance Set.", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", set->name);
    w->addButton ("Rename", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, index] (int result)
    {
        if (result != 1) return;
        const auto name = w->getTextEditorContents ("name");
        attempt ([&]
        {
            library.renamePlanned (index, name);
            refreshFilters();
            showSet (planBase + index);
        });
    }), true);
}

void MainComponent::removeSelected()
{
    const auto ids = selectedIds();
    if (ids.isEmpty() || mode == Mode::edit) return;
    const auto what = ids.size() == 1 ? library.find (ids[0])->name : plural (ids.size(), "preset");
    question = juce::AlertWindow::showScopedAsync (
        juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
            .withTitle ("Remove " + what + "?")
            .withMessage ("The preset files go to the Trash. Their tags and notes are deleted. Nothing changes on the Moog One.")
            .withButton ("Remove").withButton ("Cancel").withAssociatedComponent (this),
        [this, ids] (int result)
        {
            if (result != 1) return;
            setMode (Mode::empty);                           // drop unsaved notes for the removed preset
            attempt ([&]
            {
                for (const auto& id : ids) library.remove (id);
                say ("Removed " + plural (ids.size(), "preset"));
            });
            gridSelection.clear();
            refreshFilters();
            refilter();
            showSelection();
        });
}

//==============================================================================
void MainComponent::paintRowBackground (juce::Graphics& g, int row, int w, int h, bool selected)
{
    if (selected) g.fillAll (selectedRow);
    else if (row % 2) g.fillAll (juce::Colours::white.withAlpha (0.02f));
    juce::ignoreUnused (w, h);
}

void MainComponent::paintCell (juce::Graphics& g, int row, int column, int w, int h, bool)
{
    if (! juce::isPositiveAndBelow (row, (int) visible.size())) return;
    const auto* e = library.find (visible[(size_t) row]);
    if (e == nullptr) return;
    if (column == colFavorite)
    {
        juce::Path star;
        star.addStar ({ (float) w * 0.5f, (float) h * 0.5f }, 5, 3.2f, 7.0f);
        g.setColour (e->favorite ? amber : muted.withAlpha (0.5f));
        if (e->favorite) g.fillPath (star); else g.strokePath (star, juce::PathStrokeType (1.0f));
        return;
    }
    if (column == colThumb)
    {
        g.setColour (e->thumbsDown ? problemRed : muted.withAlpha (0.5f));
        drawThumb (g, { (float) w * 0.5f, (float) h * 0.5f }, 7.0f, e->thumbsDown);
        return;
    }
    const auto s = column == colName ? (e->name.isEmpty() ? juce::String ("(unnamed)") : e->name)
                 : column == colCategory ? e->category : column == colMood ? e->mood
                 : column == colSynths ? e->synthNames()
                 : column == colSlot ? library.slotsOf (e->id).joinIntoString (", ") : e->tags.joinIntoString (", ");
    g.setFont (font (14.0f, column == colName));
    g.setColour (column == colName ? text : muted);
    g.drawText (s, 6, 0, w - 10, h, juce::Justification::centredLeft);
}

void MainComponent::cellClicked (int row, int column, const juce::MouseEvent&)
{
    if (mode == Mode::edit || ! juce::isPositiveAndBelow (row, (int) visible.size())) return;
    if (column == colFavorite) toggleFavorite (visible[(size_t) row]);
    else if (column == colThumb) toggleThumbsDown (visible[(size_t) row]);
}

bool MainComponent::keyPressed (const juce::KeyPress& k)
{
    const auto cmd = juce::ModifierKeys::commandModifier;
    if (k == juce::KeyPress ('f', cmd, 0)) { search.grabKeyboardFocus(); search.selectAll(); return true; }
    if (k == juce::KeyPress ('i', cmd, 0)) { chooseImport(); return true; }
    if (k == juce::KeyPress ('e', cmd, 0) && mode == Mode::view) { beginEdit(); return true; }
    if (k == juce::KeyPress ('s', cmd, 0) && mode == Mode::edit) { saveBtn.triggerClick(); return true; }
    if (k == juce::KeyPress ('f') && mode == Mode::view) { toggleFavorite (shownId); return true; }
    if (k == juce::KeyPress ('d') && mode == Mode::view) { toggleThumbsDown (shownId); return true; }
    if (k == juce::KeyPress (juce::KeyPress::spaceKey) && mode == Mode::view) { audition(); return true; }
    return false;
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (background);
    auto b = getLocalBounds();
    b.removeFromTop (54);
    b.removeFromBottom (28);
    g.setColour (panel);
    g.fillRect (b.removeFromRight (juce::jmax (360, getWidth() * 36 / 100)));
    g.setColour (line);
    g.drawHorizontalLine (53, 0.0f, (float) getWidth());
    g.drawHorizontalLine (getHeight() - 28, 0.0f, (float) getWidth());
}

int MainComponent::subtitleHeight (int width) const
{
    juce::AttributedString a;
    a.append (subtitle.getText(), subtitle.getFont());
    juce::TextLayout layout;
    layout.createLayout (a, (float) width - 12.0f);
    return juce::jlimit (25, 110, (int) std::ceil (layout.getHeight()) + 10);
}

void MainComponent::resized()
{
    auto b = getLocalBounds();
    status.setBounds (b.removeFromBottom (28).reduced (8, 2));
    auto bar = b.removeFromTop (54).reduced (12, 11);
    removeBtn.setBounds (bar.removeFromRight (84));
    bar.removeFromRight (8);
    exportBtn.setBounds (bar.removeFromRight (96));
    bar.removeFromRight (8);
    importBtn.setBounds (bar.removeFromRight (90));
    bar.removeFromRight (10);
    duplicates.setBounds (bar.removeFromRight (104));
    favorites.setBounds (bar.removeFromRight (98));
    bar.removeFromRight (6);
    mood.setBounds (bar.removeFromRight (130));
    bar.removeFromRight (8);
    category.setBounds (bar.removeFromRight (140));
    bar.removeFromRight (8);
    search.setBounds (bar);

    auto d = b.removeFromRight (juce::jmax (360, getWidth() * 36 / 100)).reduced (16, 12);
    auto strip = b.removeFromTop (40).reduced (8, 6);
    view.setBounds (strip.removeFromLeft (220));
    selectSetBtn.setBounds (strip.removeFromRight (84));
    strip.removeFromRight (6);
    channel.setBounds (strip.removeFromRight (74));
    strip.removeFromRight (6);
    port.setBounds (strip.removeFromRight (210));
    count.setBounds (strip.withTrimmedLeft (8));
    table.setBounds (b);
    grid.setBounds (b);
    hint.setBounds (b.withTrimmedTop (30));
    auto top = d.removeFromTop (30);
    if (mode == Mode::view) { editBtn.setBounds (top.removeFromRight (104)); top.removeFromRight (8); }
    if (mode == Mode::edit)
    {
        saveBtn.setBounds (top.removeFromRight (92));
        top.removeFromRight (8);
        cancelBtn.setBounds (top.removeFromRight (74));
        top.removeFromRight (8);
    }
    title.setBounds (top);
    subtitle.setBounds (d.removeFromTop (subtitleHeight (d.getWidth())));
    summary.setBounds (d.withTrimmedTop (4));
    if (mode == Mode::view)
    {
        auto labels = d.removeFromTop (20);
        favorite.setBounds (labels.removeFromRight (92));
        thumbsDown.setBounds (labels.removeFromRight (116));
        tagsLabel.setBounds (labels);
        tags.setBounds (d.removeFromTop (27));
        d.removeFromTop (4);
        notesLabel.setBounds (d.removeFromTop (20));
        notes.setBounds (d.removeFromTop (56));
    }
    d.removeFromTop (10);
    rows.setBounds (d);
    editor.setBounds (d);
}

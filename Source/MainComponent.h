// The OneLib window: search and filters on top, preset table on the left, details on the right.
// Selecting one preset shows it, selecting two compares them.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Library.h"
#include "MidiOut.h"

struct OneLookAndFeel : juce::LookAndFeel_V4
{
    OneLookAndFeel();
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
};

// Read-only rows: headings, label/value pairs, and label/value/value for comparisons.
class RowList : public juce::Component, private juce::ListBoxModel
{
public:
    struct Row { juce::String label, a, b; bool heading = false; };
    RowList();
    void setRows (std::vector<Row>, bool twoValues);
    void resized() override { list.setBounds (getLocalBounds()); }

private:
    int getNumRows() override { return (int) rows.size(); }
    void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
    juce::String getNameForRow (int) override;
    juce::ListBox list { {}, this };
    std::vector<Row> rows;
    bool two = false;
};

// Counts for the whole library, shown while no preset is selected.
class StatsPanel : public juce::Component
{
public:
    StatsPanel();
    void set (Library::Stats s);
    bool userSpaceOnly() const { return userSpaceBtn.getToggleState(); }
    std::function<void()> onScope;                       // the choice between the whole library and the User Space changed
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    bool hasChoice() const { return stats.userSpaceFile.isNotEmpty() && stats.inUserSpace < stats.all; }

    Library::Stats stats;
    juce::TextButton wholeBtn { "Whole library" }, userSpaceBtn { "User Space" };
};

// One Performance Set: banks A-H down, presets 1-8 across.
class SetGrid : public juce::Component, public juce::DragAndDropContainer
{
public:
    struct Cell { juce::String id, name, category; bool present = false, matches = true, favorite = false, thumbsDown = false; };
    SetGrid();
    ~SetGrid() override;
    void setCells (std::vector<Cell>);                   // 64, A1 first
    void setSelected (const juce::StringArray& ids);
    std::function<void (int slot, bool addToSelection)> onPick;
    std::function<void (int from, int to)> onMove;       // dragged onto another slot
    std::function<void (int slot)> onMenu;               // right-click
    bool editable = false;                               // allows onMove and onMenu
    bool keyPressed (const juce::KeyPress&) override;    // arrows step through the matching presets
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Pad;
    juce::Rectangle<int> cellBounds (int index) const;
    std::vector<std::unique_ptr<Pad>> pads;
    int current = -1;                                    // the last slot picked
};

class MainComponent : public juce::Component,
                      public juce::FileDragAndDropTarget,
                      private juce::TableListBoxModel
{
public:
    explicit MainComponent (Library&);
    ~MainComponent() override;

    void importPaths (const juce::StringArray&);
    void commitNotes();                                  // saves edited tags and notes, if any
    void select (const juce::StringArray& names);        // used by the snapshot tool
    void beginEdit();
    void showSet (int index);                            // -1 for all presets, planBase and up for planned sets
    static constexpr int planBase = 1000;
    void makePlan();                                     // or starts it over
    void movePlanned (int from, int to);                 // swaps two slots of the planned set on show
    void sendToPlanned (int slot, int set);              // to the first free slot of another planned set, or -1 to take it out
    void saveEdit();

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override { return importer == nullptr; }
    void filesDropped (const juce::StringArray& files, int, int) override { importPaths (files); }

private:
    class Importer;
    class EditField;
    enum class Mode { empty, view, compare, edit };
    enum Column { colFavorite = 1, colThumb, colName, colCategory, colMood, colSynths, colTags, colSlot };

    // TableListBoxModel
    int getNumRows() override { return (int) visible.size(); }
    void paintRowBackground (juce::Graphics&, int, int, int, bool) override;
    void paintCell (juce::Graphics&, int, int, int, int, bool) override;
    void cellClicked (int, int, const juce::MouseEvent&) override;
    void selectedRowsChanged (int) override;
    void sortOrderChanged (int, bool) override;
    void deleteKeyPressed (int) override { removeSelected(); }

    void refreshFilters();
    void refilter();                                           // rebuilds the table, keeping the selection
    void refreshSummary();
    juce::StringArray tableIds() const;
    juce::StringArray selectedIds() const;               // from the grid or the table, whichever is showing
    void selectionChanged();
    void clearFilters();
    void updateGrid();
    void pick (int slot, bool addToSelection);
    const PerformanceSet* shown() const;                 // the set on show, or null
    bool showingPlan() const { return shownSet >= planBase; }
    void viewChosen();
    void planMenu (int slot);
    int expectedSetNumber() const;                       // the set the One needs loaded for the preset just called up, or 0
    int liveSet() const;                                 // the set assumed to be loaded on the One, or -1
    void audition (int slot = -1);                       // calls up the selected preset, at this slot if given
    void refreshPorts();
    void selectIds (const juce::StringArray&);
    void showSelection();
    void setMode (Mode);
    int subtitleHeight (int width) const;
    void toggleFavorite (const juce::String& id);
    void toggleThumbsDown (const juce::String& id);
    void chooseWriteUserSpace (bool pickOne);
    void nameAndWriteUserSpace (const juce::File& original);
    void renameOpenSet();
    void chooseImport();
    void chooseExport();
    void removeSelected();
    void finishImport();
    void say (const juce::String&, bool problem = false);
    void attempt (const std::function<void()>&);         // reports errors in the status line

    Library& library;
    OneLookAndFeel lnf;
    std::vector<juce::String> visible;                   // ids, in table order
    int sortColumn = colName;
    bool sortForwards = true;
    Mode mode = Mode::empty;
    juce::String shownId;

    juce::TextEditor search;
    juce::ComboBox category, mood, view;
    juce::Label count;
    SetGrid grid;
    StatsPanel summary;
    int shownSet = -1;                                   // index into library.sets(), or planBase + index into library.plan()
    int lastSet = -1;
    juce::StringArray gridSelection;
    MidiOut midi;
    juce::ComboBox port, channel;
    juce::TextButton selectSetBtn { "Select set" };
    bool quiet = false;                                  // selection is changing, but not by hand
    juce::ToggleButton thumbsDown { "Thumbs down" }, favorite { "Favorite" }, favorites { "Favorites" }, duplicates { "Duplicates" };
    juce::TextButton importBtn { "Import..." }, exportBtn { "Export..." }, removeBtn { "Remove" };
    juce::TableListBox table { {}, this };
    juce::Label hint, title, subtitle, status;
    juce::TextButton editBtn { "Edit a copy" }, saveBtn { "Save copy" }, cancelBtn { "Cancel" };
    juce::Label tagsLabel { {}, "Tags, separated by commas" }, notesLabel { {}, "Notes" };
    juce::TextEditor tags, notes;
    RowList rows;
    juce::PropertyPanel editor;
    std::vector<EditField*> fields;                      // owned by editor

    std::unique_ptr<Importer> importer;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::ScopedMessageBox question;
    juce::TooltipWindow tooltips { this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};

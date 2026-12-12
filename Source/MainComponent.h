// The OneLib window: search and filters on top, preset table on the left, details on the right.
// Selecting one preset shows it, selecting two compares them.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Library.h"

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
    enum Column { colFavorite = 1, colName, colCategory, colMood, colSynths, colTags };

    // TableListBoxModel
    int getNumRows() override { return (int) visible.size(); }
    void paintRowBackground (juce::Graphics&, int, int, int, bool) override;
    void paintCell (juce::Graphics&, int, int, int, int, bool) override;
    void cellClicked (int, int, const juce::MouseEvent&) override;
    void selectedRowsChanged (int) override;
    void sortOrderChanged (int, bool) override;
    void deleteKeyPressed (int) override { removeSelected(); }

    void refreshFilters();
    void refilter();                                     // rebuilds the table, keeping the selection
    juce::StringArray selectedIds() const;
    void selectIds (const juce::StringArray&);
    void showSelection();
    void setMode (Mode);
    void toggleFavorite (const juce::String& id);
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
    juce::ComboBox category, mood;
    juce::ToggleButton favorites { "Favorites" }, duplicates { "Duplicates" };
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

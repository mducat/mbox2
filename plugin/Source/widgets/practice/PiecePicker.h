#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace mbox
{

/**
    Choice of a piece among many: shelves on the left (the project, the genres,
    the composers), the pieces of the shelf on the right, and a search that looks
    through all of them. Shown over the tab while a piece is being chosen.
*/
class PiecePicker final : public juce::Component
{
public:
    struct Piece
    {
        juce::String id;       // given back by onChosen
        juce::String title;
        juce::String author;   // under the title
        juce::String genre;    // empty: a space of the project
        juce::StringArray composers; // names without dates
        juce::String record;   // "92 % à ×0,75", may be empty
    };

    PiecePicker();
    ~PiecePicker() override;

    /** Shows the pieces, in the order of the genres; `current` is marked. */
    void open (std::vector<Piece> pieces, const juce::String& current);

    std::function<void (const juce::String& id)> onChosen;
    std::function<void()> onClosed;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    /** Text as it is searched: no capitals, no accents, and "y" like "i" ("Tchaikovsky" finds "Tchaïkovski"). */
    static juce::String folded (const juce::String&);

private:
    struct Shelf
    {
        enum class Kind { heading, project, all, genre, composer };
        Kind kind;
        juce::String name;
        int count = 0;
    };

    /** A list of rows drawn by functions. */
    class List final : public juce::ListBox,
                       private juce::ListBoxModel
    {
    public:
        List();
        ~List() override { setModel (nullptr); }
        std::function<int()> count;
        std::function<void (juce::Graphics&, int row, juce::Rectangle<int>, bool selected, bool hovered)> draw;
        std::function<void (int row)> clicked;

    private:
        int getNumRows() override { return count ? count() : 0; }
        void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
        void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    };

    void buildShelves();
    void refreshRows();
    void choose (int row);
    void moveTo (int row, int direction);
    bool isOn (const Piece&, const Shelf&) const;

    /** A line of the right side: a piece, or the name of a genre. */
    struct Row
    {
        int piece = -1;
        juce::String heading;
    };

    std::vector<Piece> pieces;
    std::vector<Shelf> shelves;
    std::vector<Row> rows;
    int shelf = 0;
    juce::String current;

    juce::TextEditor search;
    juce::TextButton closeButton;
    List shelfList, pieceList;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PiecePicker)
};

} // namespace mbox

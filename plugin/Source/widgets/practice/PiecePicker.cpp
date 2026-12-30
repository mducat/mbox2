#include "PiecePicker.h"

#include "../Widget.h"

#include <algorithm>
#include <map>

namespace mbox
{

namespace
{
    constexpr int kShelfHeight = 25, kPieceHeight = 42;
}

PiecePicker::List::List()
{
    setModel (this);
    setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    setMouseMoveSelectsRows (false);
}

void PiecePicker::List::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool isSelected)
{
    if (! draw || row < 0 || row >= getNumRows())
        return;
    const auto* component = getComponentForRowNumber (row);
    draw (g, row, { 0, 0, width, height }, isSelected, component != nullptr && component->isMouseOver (true));
}

void PiecePicker::List::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    if (clicked)
        clicked (row);
}

PiecePicker::PiecePicker()
{
    search.setFont (juce::FontOptions (15.0f));
    search.setJustification (juce::Justification::centredLeft);
    search.onTextChange = [this] { refreshRows(); }; // repaints the invitation too
    search.onReturnKey = [this] { choose (pieceList.getSelectedRow()); };
    search.onEscapeKey = [this] { if (onClosed) onClosed(); };
    closeButton.setButtonText (loc ("Fermer"));
    closeButton.onClick = [this] { if (onClosed) onClosed(); };

    shelfList.setRowHeight (kShelfHeight);
    shelfList.count = [this] { return static_cast<int> (shelves.size()); };
    shelfList.clicked = [this] (int row)
    {
        if (shelves[static_cast<std::size_t> (row)].kind == Shelf::Kind::heading)
            return;
        shelf = row;
        search.setText ({}, juce::dontSendNotification);
        refreshRows();
    };
    shelfList.draw = [this] (juce::Graphics& g, int row, juce::Rectangle<int> r, bool, bool hovered)
    {
        const auto& s = shelves[static_cast<std::size_t> (row)];
        if (s.kind == Shelf::Kind::heading)
        {
            g.setColour (colours::textDim);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawFittedText (s.name, r.reduced (10, 0).withTrimmedTop (6), juce::Justification::centredLeft, 1, 0.8f);
            return;
        }
        const bool on = row == shelf && search.isEmpty();
        const auto area = r.toFloat().reduced (2.0f, 1.0f);
        if (on || hovered)
        {
            g.setColour (on ? colours::accent.withAlpha (0.22f) : colours::dim.withAlpha (0.5f));
            g.fillRoundedRectangle (area, 4.0f);
        }
        auto text = r.reduced (10, 0);
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (juce::String (s.count), text.removeFromRight (24), juce::Justification::centredRight);
        g.setColour (on ? colours::text : colours::text.withAlpha (0.8f));
        g.setFont (juce::FontOptions (14.0f, on ? juce::Font::bold : juce::Font::plain));
        g.drawFittedText (s.name.upToFirstOccurrenceOf (" (", false, false), text, juce::Justification::centredLeft, 1, 0.75f);
    };

    pieceList.setRowHeight (kPieceHeight);
    pieceList.count = [this] { return static_cast<int> (rows.size()); };
    pieceList.clicked = [this] (int row) { choose (row); };
    pieceList.draw = [this] (juce::Graphics& g, int row, juce::Rectangle<int> r, bool selected, bool hovered)
    {
        const auto& line = rows[static_cast<std::size_t> (row)];
        if (line.piece < 0)
        {
            g.setColour (colours::accent);
            g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
            g.drawFittedText (line.heading, r.reduced (10, 4), juce::Justification::bottomLeft, 1, 0.8f);
            return;
        }
        const auto& p = pieces[static_cast<std::size_t> (line.piece)];
        const bool isCurrent = p.id == current;
        const auto area = r.toFloat().reduced (2.0f, 1.5f);
        g.setColour (colours::panel.brighter (hovered || selected ? 0.22f : 0.08f));
        g.fillRoundedRectangle (area, 4.0f);
        if (isCurrent || selected)
        {
            g.setColour (isCurrent ? colours::accent : colours::accent.withAlpha (0.5f));
            g.drawRoundedRectangle (area.reduced (0.5f), 4.0f, 1.0f);
        }
        auto text = r.reduced (12, 4);
        if (p.record.isNotEmpty())
        {
            g.setColour (juce::Colour (0xff66d17a));
            g.setFont (juce::FontOptions (12.5f));
            g.drawFittedText (p.record, text.removeFromRight (juce::jmin (130, text.getWidth() / 3)), juce::Justification::centredRight, 1, 0.75f);
        }
        if (p.author.isNotEmpty())
        {
            g.setColour (colours::textDim.brighter (0.2f));
            g.setFont (juce::FontOptions (12.0f));
            g.drawFittedText (p.author, text.removeFromBottom (15), juce::Justification::centredLeft, 1, 0.8f);
        }
        g.setColour (colours::text);
        g.setFont (juce::FontOptions (14.5f, juce::Font::bold));
        g.drawFittedText (p.title, text, juce::Justification::centredLeft, 1, 0.75f);
    };

    for (auto* c : std::initializer_list<juce::Component*> { &search, &closeButton, &shelfList, &pieceList })
        addAndMakeVisible (*c);
    shelfList.setWantsKeyboardFocus (false);
    pieceList.setWantsKeyboardFocus (false);
    closeButton.setWantsKeyboardFocus (false);
    setWantsKeyboardFocus (true);
}

PiecePicker::~PiecePicker() = default;

juce::String PiecePicker::folded (const juce::String& text)
{
    // With the accented capitals: toLowerCase() leaves them alone in some locales.
    static const auto accented = juce::String::fromUTF8 ("àáâãäåçèéêëìíîïñòóôõöøùúûüýÿąćęłńśźży’ÀÁÂÃÄÅÇÈÉÊËÌÍÎÏÑÒÓÔÕÖØÙÚÛÜÝĄĆĘŁŃŚŹŻ");
    static const auto plain    = juce::String::fromUTF8 ("aaaaaaceeeeiiiinoooooouuuuiiacelnszzi'aaaaaaceeeeiiiinoooooouuuuiacelnszz");
    return text.toLowerCase().replaceCharacters (accented, plain);
}

void PiecePicker::open (std::vector<Piece> newPieces, const juce::String& currentId)
{
    // The composers of a genre together, by surname.
    const auto surname = [] (const Piece& p) { return folded (p.composers.isEmpty() ? p.author : p.composers[0].fromLastOccurrenceOf (" ", false, false)); };
    std::vector<juce::String> genres;
    for (const auto& p : newPieces)
        if (std::find (genres.begin(), genres.end(), p.genre) == genres.end())
            genres.push_back (p.genre);
    const auto genreOf = [&] (const Piece& p) { return std::find (genres.begin(), genres.end(), p.genre) - genres.begin(); };
    std::stable_sort (newPieces.begin(), newPieces.end(), [&] (const Piece& a, const Piece& b)
    {
        if (genreOf (a) != genreOf (b))
            return genreOf (a) < genreOf (b);
        return a.genre.isNotEmpty() && surname (a) < surname (b);
    });
    pieces = std::move (newPieces);
    current = currentId;
    buildShelves();

    search.setText ({}, juce::dontSendNotification);
    // The project when the piece comes from it, else everything.
    const auto chosen = std::find_if (pieces.begin(), pieces.end(), [this] (const Piece& p) { return p.id == current; });
    const auto wanted = chosen != pieces.end() && chosen->genre.isEmpty() ? Shelf::Kind::project : Shelf::Kind::all;
    shelf = static_cast<int> (std::find_if (shelves.begin(), shelves.end(), [wanted] (const Shelf& s) { return s.kind == wanted; }) - shelves.begin());
    refreshRows();
    setVisible (true);
    toFront (false);
    search.grabKeyboardFocus();
}

void PiecePicker::buildShelves()
{
    using Kind = Shelf::Kind;
    shelves = { { Kind::project, loc ("Mon projet") }, { Kind::all, loc ("Toute la bibliothèque") }, { Kind::heading, loc ("Genres") } };
    for (const auto& p : pieces)
        if (p.genre.isNotEmpty() && std::none_of (shelves.begin(), shelves.end(), [&] (const Shelf& s) { return s.kind == Kind::genre && s.name == p.genre; }))
            shelves.push_back ({ Kind::genre, p.genre });

    // Only the composers with several pieces: the others are found by genre or by name.
    std::map<juce::String, std::pair<juce::String, int>> composers; // by surname
    for (const auto& p : pieces)
        for (const auto& c : p.composers)
        {
            auto& entry = composers[folded (c.fromLastOccurrenceOf (" ", false, false) + " " + c)];
            entry.first = c;
            ++entry.second;
        }
    shelves.push_back ({ Kind::heading, loc ("Compositeurs") });
    for (const auto& [surname, entry] : composers)
        if (entry.second > 1)
            shelves.push_back ({ Kind::composer, entry.first });

    for (auto& s : shelves)
        s.count = static_cast<int> (std::count_if (pieces.begin(), pieces.end(), [&] (const Piece& p) { return isOn (p, s); }));
    shelfList.updateContent();
}

bool PiecePicker::isOn (const Piece& p, const Shelf& s) const
{
    switch (s.kind)
    {
        case Shelf::Kind::heading:  return false;
        case Shelf::Kind::project:  return p.genre.isEmpty();
        case Shelf::Kind::all:      return p.genre.isNotEmpty();
        case Shelf::Kind::genre:    return p.genre == s.name;
        case Shelf::Kind::composer: return p.composers.contains (s.name);
    }
    return false;
}

void PiecePicker::refreshRows()
{
    rows.clear();
    const auto words = juce::StringArray::fromTokens (folded (search.getText()), " ", "");
    const auto& shown = shelves[static_cast<std::size_t> (shelf)];
    const bool searching = search.getText().trim().isNotEmpty();
    const bool headings = searching || shown.kind == Shelf::Kind::all;
    juce::String genre;
    int selected = -1;
    for (int i = 0; i < static_cast<int> (pieces.size()); ++i)
    {
        const auto& p = pieces[static_cast<std::size_t> (i)];
        const auto text = folded (p.title + " " + p.author + " " + p.genre);
        const bool found = searching ? std::all_of (words.begin(), words.end(), [&] (const juce::String& w) { return text.contains (w); })
                                     : isOn (p, shown);
        if (! found)
            continue;
        const auto heading = p.genre.isEmpty() ? loc ("Mon projet") : p.genre;
        if (headings && heading != genre)
            rows.push_back ({ -1, heading });
        genre = heading;
        if (p.id == current || (searching && selected < 0))
            selected = static_cast<int> (rows.size());
        rows.push_back ({ i, {} });
    }
    pieceList.updateContent();
    pieceList.deselectAllRows();
    pieceList.setVerticalPosition (0.0);
    if (selected >= 0)
        pieceList.selectRow (selected);
    pieceList.repaint();
    shelfList.repaint();
    repaint();
}

void PiecePicker::choose (int row)
{
    if (row < 0 || row >= static_cast<int> (rows.size()) || rows[static_cast<std::size_t> (row)].piece < 0)
        return;
    if (onChosen)
        onChosen (pieces[static_cast<std::size_t> (rows[static_cast<std::size_t> (row)].piece)].id);
}

void PiecePicker::moveTo (int row, int direction)
{
    while (row >= 0 && row < static_cast<int> (rows.size()) && rows[static_cast<std::size_t> (row)].piece < 0)
        row += direction;
    if (row >= 0 && row < static_cast<int> (rows.size()))
        pieceList.selectRow (row);
}

bool PiecePicker::keyPressed (const juce::KeyPress& key)
{
    // The search field leaves these keys to its parent.
    if (key == juce::KeyPress::downKey)
        moveTo (pieceList.getSelectedRow() + 1, 1);
    else if (key == juce::KeyPress::upKey)
        moveTo (pieceList.getSelectedRow() - 1, -1);
    else if (key == juce::KeyPress::returnKey)
        choose (pieceList.getSelectedRow());
    else if (key == juce::KeyPress::escapeKey)
    {
        if (onClosed)
            onClosed();
    }
    else
        return false;
    return true;
}

void PiecePicker::resized()
{
    auto area = getLocalBounds().reduced (8);
    auto top = area.removeFromTop (28);
    closeButton.setBounds (top.removeFromRight (84));
    top.removeFromRight (6);
    search.setBounds (top);
    area.removeFromTop (8);
    shelfList.setBounds (area.removeFromLeft (juce::jlimit (160, 240, area.getWidth() / 4)));
    area.removeFromLeft (10);
    pieceList.setBounds (area);
}

void PiecePicker::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    g.setColour (colours::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
    g.setColour (colours::dim);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);
    if (rows.empty())
    {
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (14.0f));
        g.drawFittedText (loc ("Aucun morceau trouvé"), pieceList.getBounds().removeFromTop (60), juce::Justification::centred, 1);
    }
}

void PiecePicker::paintOverChildren (juce::Graphics& g)
{
    // The text field hides its own invitation as soon as it has the focus, which is always here.
    if (! search.isEmpty())
        return;
    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (14.0f));
    g.drawFittedText (loc ("Chercher un titre ou un compositeur"), search.getBounds().reduced (12, 0), juce::Justification::centredLeft, 1, 0.8f);
}

} // namespace mbox

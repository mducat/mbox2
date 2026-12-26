#include "mbox/theory/Scala.h"
#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>

namespace mbox::theory::scala
{

namespace
{
    constexpr double kMiddleCToA4Cents = 900.0; // same convention as Tuning

    std::string_view trimLeft (std::string_view s) noexcept
    {
        while (! s.empty() && (s.front() == ' ' || s.front() == '\t'))
            s.remove_prefix (1);
        return s;
    }

    std::string_view trim (std::string_view s) noexcept
    {
        s = trimLeft (s);
        while (! s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n'))
            s.remove_suffix (1);
        return s;
    }

    /** Lines of the file, without the comment lines ("!" first). */
    std::vector<std::string_view> contentLines (std::string_view text)
    {
        // A UTF-8 byte order mark would otherwise end up in the description.
        if (text.substr (0, 3) == "\xEF\xBB\xBF")
            text.remove_prefix (3);

        std::vector<std::string_view> lines;
        while (! text.empty())
        {
            const auto end = text.find ('\n');
            auto line = trim (text.substr (0, end));
            if (line.empty() || line.front() != '!')
                lines.push_back (line);
            if (end == std::string_view::npos)
                break;
            text.remove_prefix (end + 1);
        }
        return lines;
    }

    /** First whitespace-separated token: Scala ignores what follows a value. */
    std::string_view firstToken (std::string_view line) noexcept
    {
        line = trimLeft (line);
        const auto end = line.find_first_of (" \t");
        return line.substr (0, end);
    }

    bool parseInt (std::string_view token, int& value) noexcept
    {
        if (! token.empty() && token.front() == '+')
            token.remove_prefix (1);
        const auto [ptr, ec] = std::from_chars (token.data(), token.data() + token.size(), value);
        return ec == std::errc() && ptr == token.data() + token.size();
    }

    bool parseDouble (std::string_view token, double& value) noexcept
    {
        if (! token.empty() && token.front() == '+')
            token.remove_prefix (1);
        // from_chars does not depend on the locale ("," decimal separator in French).
        const auto [ptr, ec] = std::from_chars (token.data(), token.data() + token.size(), value);
        return ec == std::errc() && ptr == token.data() + token.size() && std::isfinite (value);
    }

    /** A pitch line: cents if it has a dot, else a ratio "a/b" or a whole number "a". */
    bool parsePitch (std::string_view token, double& cents) noexcept
    {
        if (token.empty())
            return false;

        if (token.find ('.') != std::string_view::npos)
            return parseDouble (token, cents);

        const auto slash = token.find ('/');
        double num = 0.0, den = 1.0;
        if (! parseDouble (token.substr (0, slash), num))
            return false;
        if (slash != std::string_view::npos && ! parseDouble (token.substr (slash + 1), den))
            return false;
        if (num <= 0.0 || den <= 0.0)
            return false;

        cents = ratioToCents (num, den);
        return true;
    }

    std::string formatNumber (double value, int decimals)
    {
        std::array<char, 64> buffer {};
        const auto [ptr, ec] = std::to_chars (buffer.data(), buffer.data() + buffer.size(), value,
                                              std::chars_format::fixed, decimals);
        if (ec != std::errc())
            return "0.0";
        std::string s (buffer.data(), ptr);
        return s == "-0.000000" ? "0.000000" : s;
    }

    /** Cents with a dot, as Scala requires ("700.0", "701.955001"). */
    std::string formatCents (double cents)
    {
        auto s = formatNumber (cents, 6);
        while (s.size() > 2 && s.back() == '0' && s[s.size() - 2] != '.')
            s.pop_back();
        return s;
    }

    /**
        The simplest ratio p/q (q <= 2048) that is this pitch, if any. Tolerance
        1e-6 cents: tables saved with the project keep 6 decimals.
    */
    std::optional<std::string> asRatio (double cents)
    {
        const double r = std::exp2 (cents / 1200.0);
        for (long long q = 1; q <= 2048; ++q)
        {
            const auto p = std::llround (r * static_cast<double> (q));
            if (p <= 0)
                continue;
            if (std::abs (ratioToCents (static_cast<double> (p), static_cast<double> (q)) - cents) < 1e-6)
                return std::to_string (p) + "/" + std::to_string (q);
        }
        return std::nullopt;
    }

    int floorDiv (int a, int b) noexcept
    {
        return a / b - ((a % b != 0) && ((a < 0) != (b < 0)) ? 1 : 0);
    }

    void fail (std::string* error, std::string message)
    {
        if (error != nullptr)
            *error = std::move (message);
    }
} // namespace

double ratioToCents (double numerator, double denominator) noexcept
{
    return numerator > 0.0 && denominator > 0.0 ? 1200.0 * std::log2 (numerator / denominator) : 0.0;
}

// ---------------------------------------------------------------------------
// .scl

std::optional<ScaleFile> parseScl (std::string_view text, std::string* error)
{
    const auto lines = contentLines (text);
    if (lines.size() < 2)
    {
        fail (error, tr ("Fichier .scl incomplet : il manque la description ou le nombre de notes."));
        return std::nullopt;
    }

    ScaleFile scale;
    scale.description = std::string (lines[0]);

    int count = 0;
    if (! parseInt (firstToken (lines[1]), count) || count < 0)
    {
        fail (error, trf ("Nombre de notes illisible : « {0} ».", lines[1]));
        return std::nullopt;
    }
    if (count == 0)
    {
        fail (error, tr ("La gamme ne contient aucune note."));
        return std::nullopt;
    }
    if (count > kMaxDivisions)
    {
        fail (error, trf ("La gamme a {0} notes : Music Box 2 en gère au plus {1} par période.", count, kMaxDivisions));
        return std::nullopt;
    }

    for (std::size_t i = 2; i < lines.size() && scale.size() < count; ++i)
    {
        if (lines[i].empty())
            continue;
        const auto token = firstToken (lines[i]);
        double cents = 0.0;
        if (! parsePitch (token, cents))
        {
            fail (error, trf ("Hauteur illisible : « {0} ».", lines[i]));
            return std::nullopt;
        }
        scale.pitchText.emplace_back (token);
        scale.cents.push_back (cents);
    }

    if (scale.size() < count)
    {
        fail (error, trf ("Le fichier annonce {0} notes mais n'en contient que {1}.", count, scale.size()));
        return std::nullopt;
    }
    if (scale.cents.back() <= 0.0)
    {
        fail (error, tr ("La dernière note (la période, en général 2/1) doit être au-dessus de 1/1."));
        return std::nullopt;
    }
    return scale;
}

// ---------------------------------------------------------------------------
// .kbm

bool KeyboardMapping::isLinear() const noexcept
{
    if (mapSize == 0)
        return true;
    if (octaveDegree != mapSize || static_cast<int> (mapping.size()) < mapSize)
        return false;
    for (int i = 0; i < mapSize; ++i)
        if (mapping[static_cast<std::size_t> (i)] != i)
            return false;
    return true;
}

KeyboardMapping KeyboardMapping::linear (double middleCHz)
{
    KeyboardMapping m;
    m.middleNote = 60;
    m.referenceNote = 60;
    m.referenceHz = middleCHz;
    return m;
}

std::optional<KeyboardMapping> parseKbm (std::string_view text, std::string* error)
{
    std::vector<std::string_view> lines;
    for (const auto line : contentLines (text))
        if (! line.empty())
            lines.push_back (line);

    if (lines.size() < 7)
    {
        fail (error, tr ("Fichier .kbm incomplet : il faut 7 valeurs avant le mapping."));
        return std::nullopt;
    }

    KeyboardMapping m;
    const std::array<std::pair<int*, const char*>, 5> ints { {
        { &m.mapSize, "taille du mapping" },
        { &m.firstNote, "première note" },
        { &m.lastNote, "dernière note" },
        { &m.middleNote, "note du degré 0" },
        { &m.referenceNote, "note de référence" },
    } };
    for (std::size_t i = 0; i < ints.size(); ++i)
    {
        if (! parseInt (firstToken (lines[i]), *ints[i].first))
        {
            fail (error, trf ("Valeur illisible ({0}) : « {1} ».", tr (ints[i].second), lines[i]));
            return std::nullopt;
        }
    }
    if (! parseDouble (firstToken (lines[5]), m.referenceHz) || m.referenceHz <= 0.0)
    {
        fail (error, trf ("Fréquence de référence illisible : « {0} ».", lines[5]));
        return std::nullopt;
    }
    if (! parseInt (firstToken (lines[6]), m.octaveDegree) || m.octaveDegree < 0)
    {
        fail (error, trf ("Degré d'octave illisible : « {0} ».", lines[6]));
        return std::nullopt;
    }
    if (m.mapSize < 0 || m.mapSize > 1024)
    {
        fail (error, trf ("Taille de mapping invalide : {0}.", m.mapSize));
        return std::nullopt;
    }
    for (const int note : { m.firstNote, m.lastNote, m.middleNote, m.referenceNote })
    {
        if (note < 0 || note > 127)
        {
            fail (error, trf ("Note MIDI hors de 0..127 : {0}.", note));
            return std::nullopt;
        }
    }

    // Missing entries are unmapped keys.
    m.mapping.assign (static_cast<std::size_t> (m.mapSize), -1);
    for (int i = 0; i < m.mapSize && 7 + static_cast<std::size_t> (i) < lines.size(); ++i)
    {
        const auto token = firstToken (lines[7 + static_cast<std::size_t> (i)]);
        int degree = -1;
        if (token == "x" || token == "X")
            continue;
        if (! parseInt (token, degree) || degree < 0)
        {
            fail (error, trf ("Entrée de mapping illisible : « {0} ».", token));
            return std::nullopt;
        }
        m.mapping[static_cast<std::size_t> (i)] = degree;
    }
    return m;
}

// ---------------------------------------------------------------------------
// Scala -> Tuning

Import toTuning (const ScaleFile& scale, const KeyboardMapping* mapping, std::string name)
{
    Import result;
    const int n = std::clamp (scale.size(), 1, kMaxDivisions);

    double period = scale.cents.empty() ? 1200.0 : scale.cents.back();
    if (period <= 0.0)
    {
        result.warnings.push_back (tr ("Période invalide : remplacée par l'octave (2/1)."));
        period = 1200.0;
    }

    // Cents of a degree of the scale as written (any degree, negative included).
    auto degreeCents = [&] (int degree)
    {
        const int within = degree - floorDiv (degree, n) * n;
        const double c = within == 0 ? 0.0 : scale.cents[static_cast<std::size_t> (within - 1)];
        return floorDiv (degree, n) * period + c;
    };

    std::vector<double> steps { 0.0 };
    bool folded = false, reordered = false;
    for (int i = 0; i + 1 < n; ++i)
    {
        double c = scale.cents[static_cast<std::size_t> (i)];
        if (c < 0.0 || c >= period)
        {
            c -= std::floor (c / period) * period;
            folded = true;
        }
        if (c <= steps.back())
            reordered = true;
        steps.push_back (c);
    }
    if (folded)
        result.warnings.push_back (tr ("Des degrés sortaient de la période : ils y ont été ramenés."));
    if (reordered)
        result.warnings.push_back (tr ("Les degrés n'étaient pas dans l'ordre croissant : ils ont été triés."));

    if (name.empty())
        name = std::string (trim (scale.description));
    if (name.empty())
        name = "Scala " + std::to_string (n);

    // An equal division of the octave written as a table (19-EDO, 31-EDO files...) becomes an N-TET: note names, exact steps.
    bool equal = ! folded && ! reordered && std::abs (period - 1200.0) < 1e-6;
    for (int i = 0; equal && i < n; ++i)
        equal = std::abs (steps[static_cast<std::size_t> (i)] - period * i / n) < 1e-4;

    auto tuning = equal ? Tuning::equal (n, period) : Tuning::fromCents (std::move (name), std::move (steps), period);

    // Pitch of degree 0 on the middle key. Without a mapping: 1/1 on middle C, A4 = 440 Hz.
    double degreeZeroHz = 440.0 * std::exp2 (-kMiddleCToA4Cents / 1200.0);
    if (mapping != nullptr)
    {
        const int keyOffset = mapping->referenceNote - mapping->middleNote;
        int referenceDegree = keyOffset;
        if (! mapping->isLinear() && static_cast<int> (mapping->mapping.size()) >= mapping->mapSize)
        {
            result.warnings.push_back (tr ("Mapping clavier non linéaire : seules la note et la fréquence de référence sont reprises (chaque touche MIDI joue la note la plus proche)."));
            const int size = mapping->mapSize;
            const int octave = mapping->octaveDegree > 0 ? mapping->octaveDegree : n;
            const int entry = mapping->mapping[static_cast<std::size_t> (keyOffset - floorDiv (keyOffset, size) * size)];
            if (entry >= 0)
                referenceDegree = floorDiv (keyOffset, size) * octave + entry;
            else
                result.warnings.push_back (tr ("La note de référence n'a pas de degré : elle est prise comme si le mapping était linéaire."));
        }
        degreeZeroHz = mapping->referenceHz * std::exp2 (-degreeCents (referenceDegree) / 1200.0);
    }

    // Degree 0 becomes the tuning's C4: of all its period transpositions, the one closest to middle C.
    const double middleCHz = 440.0 * std::exp2 (-kMiddleCToA4Cents / 1200.0);
    const double periods = std::round (1200.0 * std::log2 (middleCHz / degreeZeroHz) / period);
    const double c4 = degreeZeroHz * std::exp2 (periods * period / 1200.0);
    result.tuning = tuning.withConcertA (c4 * std::exp2 (kMiddleCToA4Cents / 1200.0));
    return result;
}

// ---------------------------------------------------------------------------
// Tuning -> Scala

std::string writeScl (const Tuning& tuning, std::string_view description)
{
    const int n = tuning.divisions();
    const bool tryRatios = ! tuning.isEqual();

    auto pitch = [&] (double cents)
    {
        if (tryRatios || std::abs (cents - 1200.0) < 1e-9)
            if (auto r = asRatio (cents))
                return *r;
        return formatCents (cents);
    };

    std::string out;
    out += "! " + tuning.name() + ".scl\n";
    out += "! Exported by Music Box 2\n";
    out += "!\n";
    out += std::string (description.empty() ? std::string_view (tuning.name()) : description) + "\n";
    out += " " + std::to_string (n) + "\n";
    out += "!\n";
    for (int i = 1; i < n; ++i)
        out += " " + pitch (tuning.stepCents (i)) + "\n";
    out += " " + pitch (tuning.periodCents()) + "\n";
    return out;
}

std::string writeKbm (const Tuning& tuning)
{
    const double middleCHz = tuning.frequencyOf (tuning.middleC());

    std::string out;
    out += "! " + tuning.name() + ".kbm\n";
    out += "! Exported by Music Box 2: linear mapping, degree 0 on middle C (MIDI 60)\n";
    out += "!\n";
    out += "! Map size:\n0\n";
    out += "! First MIDI note number to retune:\n0\n";
    out += "! Last MIDI note number to retune:\n127\n";
    out += "! Middle note where the first entry of the mapping is mapped to:\n60\n";
    out += "! Reference note for which frequency is given:\n60\n";
    out += "! Frequency to tune the above note to:\n" + formatNumber (middleCHz, 6) + "\n";
    out += "! Scale degree to consider as formal octave:\n" + std::to_string (tuning.divisions()) + "\n";
    out += "! Mapping.\n";
    return out;
}

} // namespace mbox::theory::scala

#ifndef BT_PROTOCOL_H
#define BT_PROTOCOL_H

#include "BtBusLink.h"
#include "StringUtils.h"
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/**
 * @file BtProtocol.h
 * @brief Textzeilen des Bluetooth-Senders auswerten, seinen Zustand nachführen und Stumm, Abtastrate und Lautstärke abgleichen, ohne Hardwarezugriff.
 */
namespace btproto
{
    constexpr uint32_t MIN_RATE = 8000;        ///< Kleinste Abtastrate, die der Sender annimmt
    constexpr uint32_t MAX_RATE = 96000;       ///< Größte Abtastrate, die der Sender annimmt
    constexpr uint8_t DEVICE_VOLUME_MAX = 127; ///< Größte Lautstärke eines Bluetooth-Geräts
    constexpr uint8_t KNOB_MAX = 100;          ///< Größte Stellung des Lautstärkereglers
    constexpr size_t ADDRESS_SIZE = 18;        ///< „AA:BB:CC:DD:EE:FF“ samt Nullbyte
    constexpr size_t NAME_BYTES = 30;          ///< Längster Gerätename in Byte UTF-8
    constexpr size_t MAX_HITS = 16;            ///< Verschiedene Geräte je Suche
    constexpr size_t WORD_SIZE = 16;           ///< Firmwarestand oder Fehlerkennung samt Nullbyte

    /**
     * @brief Rechnet die Stellung des Reglers 0 bis 100 in die Gerätelautstärke 0 bis 127 um, gerundet.
     *
     * toKnob() kehrt das für jede Stellung genau um.
     */
    inline uint8_t toDevice(uint8_t knob)
    {
        const unsigned value = knob > KNOB_MAX ? KNOB_MAX : knob;
        return static_cast<uint8_t>((value * DEVICE_VOLUME_MAX + KNOB_MAX / 2) / KNOB_MAX);
    }

    /** @brief Rechnet eine Gerätelautstärke 0 bis 127 in die Stellung des Reglers um, gerundet. */
    inline uint8_t toKnob(uint8_t level)
    {
        const unsigned value = level > DEVICE_VOLUME_MAX ? DEVICE_VOLUME_MAX : level;
        return static_cast<uint8_t>((value * KNOB_MAX + DEVICE_VOLUME_MAX / 2) / DEVICE_VOLUME_MAX);
    }

    /** @brief Setzt Zeilen aus einzelnen Zeichen zusammen. Leere, zu lange und Zeilen mit Steuerzeichen werden verworfen. */
    class LineReader
    {
    public:
        /** @brief Verwirft eine angefangene Zeile. */
        void reset()
        {
            m_used = 0;
            m_invalid = false;
        }

        /** @brief Nimmt ein Zeichen auf. @return true, wenn damit eine gültige Zeile in line() vollständig ist. */
        bool push(char c)
        {
            if (c == '\n')
            {
                m_line[m_used] = '\0';
                const bool complete = !m_invalid && m_used > 0;
                reset();
                return complete;
            }
            if (c < 0x20 || c > 0x7E || m_used >= btlink::LINE_SIZE)
                m_invalid = true;
            else
                m_line[m_used++] = c;
            return false;
        }

        const char *line() const { return m_line; } ///< Zuletzt vollständige Zeile, gültig bis zum nächsten Zeichen

    private:
        char m_line[btlink::LINE_SIZE + 1] = {}; ///< Laufende oder zuletzt vollständige Zeile
        size_t m_used = 0;                       ///< Belegte Zeichen der laufenden Zeile
        bool m_invalid = false;                  ///< Laufende Zeile wird verworfen
    };

    /** @brief Zustand des Senders. */
    enum class LinkState : uint8_t
    {
        UNKNOWN,    ///< Noch keine Angabe
        IDLE,       ///< Weder Suche noch Verbindung
        SEARCHING,  ///< Sucht Geräte
        CONNECTING, ///< Baut eine Verbindung auf, auch in der Pause zwischen zwei Versuchen
        CONNECTED   ///< Gerät verbunden
    };

    /** @brief Ein Bluetooth-Gerät. */
    struct Device
    {
        char address[ADDRESS_SIZE] = {}; ///< Adresse in Großbuchstaben, leer ohne Gerät
        char name[NAME_BYTES + 1] = {};  ///< Name in UTF-8, leer, solange unbekannt
        int8_t rssi = 0;                 ///< Empfangsstärke in dBm, nur bei rssiKnown
        bool rssiKnown = false;          ///< Die Suche lieferte eine Empfangsstärke
    };

    /** @brief Art einer Zeile des Senders. */
    enum class Reply : uint8_t
    {
        HELLO,           ///< HALLO STAND=<Stand>, auch unaufgefordert nach einem Neustart des Senders
        SEARCH_STARTED,  ///< SUCHE LAEUFT
        FOUND,           ///< TREFFER <Adresse> <RSSI|?>[ <Name>], unaufgefordert
        SEARCH_END,      ///< SUCHE ENDE <Anzahl>, unaufgefordert
        CONNECT_STARTED, ///< VERBINDE LAEUFT
        CONNECTED,       ///< VERBUNDEN <Adresse>[ <Name>], unaufgefordert, mit nachgefragtem Namen auch ein zweites Mal
        DISCONNECTED,    ///< GETRENNT <Adresse>, unaufgefordert: Verbindung beendet oder letzter Versuch gescheitert
        DISCONNECT_DONE, ///< TRENNE OK
        FORGET_DONE,     ///< VERGISS OK
        TONE_STARTED,    ///< TESTTON LAEUFT
        MUTE_DONE,       ///< STUMM AN oder STUMM AUS
        RATE_DONE,       ///< RATE <Hz>
        VOLUME_DONE,     ///< LAUTSTAERKE <0..127>
        DEVICE_VOLUME,   ///< KOPFHOERER <0..127>, unaufgefordert
        STATUS,          ///< STATUS <Zustand> <Adresse|->[ <Name>]
        DIAGNOSE_DONE,   ///< RADIO OK
        FAILURE          ///< FEHLER <Kennung>
    };

    /** @brief Ausgewertete Zeile. */
    struct Message
    {
        Reply kind = Reply::FAILURE;          ///< Art der Zeile
        LinkState state = LinkState::UNKNOWN; ///< Bei STATUS
        Device device;                        ///< Bei FOUND, CONNECTED, DISCONNECTED und STATUS, bei STATUS leer für „-“
        char word[WORD_SIZE] = {};            ///< Bei HELLO der Firmwarestand, bei FAILURE die Kennung
        bool muted = true;                    ///< Bei MUTE_DONE
        uint32_t rate = 0;                    ///< Bei RATE_DONE in Hz
        uint8_t level = 0;                    ///< Bei VOLUME_DONE und DEVICE_VOLUME, 0 bis 127
    };

    /** @brief true für Zeilen, die ein Befehl auslöst. Alle anderen kommen von selbst. */
    inline bool isAnswer(Reply kind)
    {
        switch (kind)
        {
        case Reply::FOUND:
        case Reply::SEARCH_END:
        case Reply::CONNECTED:
        case Reply::DISCONNECTED:
        case Reply::DEVICE_VOLUME:
            return false;
        default:
            return true;
        }
    }

    /** @brief Wert einer Hexziffer, -1 für jedes andere Zeichen. */
    inline int hexValue(char c)
    {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'A' && c <= 'F')
            return c - 'A' + 10;
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        return -1;
    }

    /** @brief Liest eine Adresse am Anfang von text und schreibt sie in Großbuchstaben. @return Zeiger dahinter, nullptr bei jedem anderen Text. */
    inline const char *readAddress(const char *text, char (&address)[ADDRESS_SIZE])
    {
        for (size_t i = 0; i + 1 < ADDRESS_SIZE; ++i)
        {
            const char c = text[i];
            if (i % 3 == 2 ? c != ':' : hexValue(c) < 0)
                return nullptr;
            address[i] = c >= 'a' && c <= 'f' ? static_cast<char>(c - 'a' + 'A') : c;
        }
        address[ADDRESS_SIZE - 1] = '\0';
        return text + ADDRESS_SIZE - 1;
    }

    /** @brief Liest das Ende einer Gerätezeile: nichts oder ein Leerzeichen und ein Name, in dem %XX für ein Byte steht. @return false bei jedem anderen Rest. */
    inline bool readOptionalName(const char *text, char (&name)[NAME_BYTES + 1])
    {
        name[0] = '\0';
        if (*text == '\0')
            return true;
        if (*text != ' ')
            return false;
        size_t used = 0;
        for (const char *p = text + 1; *p; ++p)
        {
            int byte = static_cast<unsigned char>(*p);
            if (byte == '%')
            {
                const int high = hexValue(p[1]);
                const int low = high < 0 ? -1 : hexValue(p[2]);
                if (low < 0)
                    return false;
                byte = high << 4 | low;
                p += 2;
            }
            if (byte < 0x20 || byte == 0x7F || used == NAME_BYTES)
                return false;
            name[used++] = static_cast<char>(byte);
        }
        name[used] = '\0';
        return used > 0;
    }

    /** @brief Liest eine Dezimalzahl bis zum Zeilenende. @return false bei jedem anderen Text oder einem Wert über maximum. */
    inline bool readNumber(const char *text, uint32_t maximum, uint32_t &value)
    {
        value = 0;
        size_t digits = 0;
        for (; *text >= '0' && *text <= '9'; ++text)
        {
            if (++digits > 6)
                return false;
            value = value * 10 + static_cast<uint32_t>(*text - '0');
        }
        return digits > 0 && *text == '\0' && value <= maximum;
    }

    /** @brief Liest die Empfangsstärke einer TREFFER-Zeile, „?“ oder -128 bis 127. @return Zeiger dahinter, nullptr bei jedem anderen Text. */
    inline const char *readRssi(const char *text, Device &device)
    {
        device.rssiKnown = false;
        if (*text == '?')
            return text + 1;
        const bool negative = *text == '-';
        const char *p = text + (negative ? 1 : 0);
        int value = 0;
        size_t digits = 0;
        for (; *p >= '0' && *p <= '9'; ++p)
        {
            if (++digits > 3)
                return nullptr;
            value = value * 10 + (*p - '0');
        }
        if (negative)
            value = -value;
        if (digits == 0 || value < -128 || value > 127)
            return nullptr;
        device.rssi = static_cast<int8_t>(value);
        device.rssiKnown = true;
        return p;
    }

    /** @brief Rest von line hinter prefix, nullptr ohne diesen Anfang. */
    inline const char *after(const char *line, const char *prefix)
    {
        const size_t length = strlen(prefix);
        return strncmp(line, prefix, length) == 0 ? line + length : nullptr;
    }

    /** @brief Übernimmt ein Wort ohne Leerzeichen bis zum Zeilenende. @return false bei leerem oder zu langem Wort. */
    inline bool readWord(const char *text, char (&word)[WORD_SIZE])
    {
        const size_t length = strlen(text);
        if (length == 0 || length >= WORD_SIZE || strchr(text, ' '))
            return false;
        memcpy(word, text, length + 1);
        return true;
    }

    /** @brief Liest „<Zustand> <Adresse|->[ <Name>]“. */
    inline bool readStatus(const char *text, Message &message)
    {
        static constexpr struct
        {
            const char *name;
            LinkState state;
        } STATES[] = {{"STILL ", LinkState::IDLE}, {"SUCHT ", LinkState::SEARCHING}, {"VERBINDET ", LinkState::CONNECTING}, {"VERBUNDEN ", LinkState::CONNECTED}};
        for (const auto &entry : STATES)
        {
            const char *rest = after(text, entry.name);
            if (!rest)
                continue;
            message.state = entry.state;
            if (strcmp(rest, "-") == 0)
                return true;
            rest = readAddress(rest, message.device.address);
            return rest && readOptionalName(rest, message.device.name);
        }
        return false;
    }

    /**
     * @brief Wertet eine Zeile des Senders aus.
     * @param line Zeile ohne Zeilenende
     * @param message Ergebnis, nur bei true gültig
     * @return false bei jeder unbekannten oder fehlerhaften Zeile
     */
    inline bool parse(const char *line, Message &message)
    {
        static constexpr struct
        {
            const char *line;
            Reply kind;
        } FIXED[] = {{"SUCHE LAEUFT", Reply::SEARCH_STARTED}, {"VERBINDE LAEUFT", Reply::CONNECT_STARTED}, {"TRENNE OK", Reply::DISCONNECT_DONE}, {"VERGISS OK", Reply::FORGET_DONE}, {"TESTTON LAEUFT", Reply::TONE_STARTED}, {"STUMM AN", Reply::MUTE_DONE}, {"STUMM AUS", Reply::MUTE_DONE}, {"RADIO OK", Reply::DIAGNOSE_DONE}};
        message = Message();
        for (const auto &entry : FIXED)
        {
            if (strcmp(line, entry.line) != 0)
                continue;
            message.kind = entry.kind;
            message.muted = strcmp(line, "STUMM AUS") != 0;
            return true;
        }

        uint32_t value = 0;
        const char *rest = nullptr;
        if ((rest = after(line, "HALLO STAND=")))
        {
            message.kind = Reply::HELLO;
            return readWord(rest, message.word);
        }
        if ((rest = after(line, "FEHLER ")))
        {
            message.kind = Reply::FAILURE;
            return readWord(rest, message.word);
        }
        if ((rest = after(line, "RATE ")))
        {
            message.kind = Reply::RATE_DONE;
            if (!readNumber(rest, MAX_RATE, value) || value < MIN_RATE)
                return false;
            message.rate = value;
            return true;
        }
        if ((rest = after(line, "LAUTSTAERKE ")) || (rest = after(line, "KOPFHOERER ")))
        {
            message.kind = line[0] == 'K' ? Reply::DEVICE_VOLUME : Reply::VOLUME_DONE;
            if (!readNumber(rest, DEVICE_VOLUME_MAX, value))
                return false;
            message.level = static_cast<uint8_t>(value);
            return true;
        }
        if ((rest = after(line, "SUCHE ENDE ")))
        {
            message.kind = Reply::SEARCH_END;
            return readNumber(rest, MAX_HITS, value);
        }
        if ((rest = after(line, "TREFFER ")))
        {
            message.kind = Reply::FOUND;
            rest = readAddress(rest, message.device.address);
            if (!rest || *rest != ' ')
                return false;
            rest = readRssi(rest + 1, message.device);
            return rest && readOptionalName(rest, message.device.name);
        }
        if ((rest = after(line, "VERBUNDEN ")) || (rest = after(line, "GETRENNT ")))
        {
            message.kind = line[0] == 'V' ? Reply::CONNECTED : Reply::DISCONNECTED;
            rest = readAddress(rest, message.device.address);
            return rest && readOptionalName(rest, message.device.name);
        }
        if ((rest = after(line, "STATUS ")))
        {
            message.kind = Reply::STATUS;
            return readStatus(rest, message);
        }
        return false;
    }

    /** @brief Stand des Senders, nachgeführt aus seinen Zeilen. */
    struct LinkView
    {
        LinkState state = LinkState::UNKNOWN; ///< Zuletzt gemeldeter Zustand
        Device device;                        ///< Gegenstelle bei CONNECTING und CONNECTED, sonst das gespeicherte Gerät, leere Adresse ohne
        Device hits[MAX_HITS];                ///< Treffer der laufenden oder letzten Suche, je Adresse einmal
        uint8_t hitCount = 0;                 ///< Belegte Plätze in hits
        bool searchDone = false;              ///< Die letzte Suche ist beendet
        char error[WORD_SIZE] = {};           ///< Kennung der letzten Ablehnung, leer ohne
        bool attemptFailed = false;           ///< Der letzte Verbindungsversuch ist gescheitert, bis zum nächsten Befehl
        int16_t deviceVolume = -1;            ///< Gerätelautstärke 0 bis 127, -1 ohne Verbindung oder bis zur ersten Meldung
        uint32_t volumeReports = 0;           ///< Zählt die Meldungen des Geräts, der Regler übernimmt jede neue
    };

    /**
     * @brief Führt view mit einer Zeile nach.
     * @return true, wenn danach STATUS den Zustand bestätigen soll: Der Sender kann danach ein anderes gespeichertes Gerät haben oder schon wieder verbinden
     */
    inline bool apply(LinkView &view, const Message &message)
    {
        switch (message.kind)
        {
        case Reply::SEARCH_STARTED:
            view.state = LinkState::SEARCHING;
            view.hitCount = 0;
            view.searchDone = false;
            return false;
        case Reply::FOUND:
            for (size_t i = 0; i < view.hitCount; ++i)
            {
                Device &hit = view.hits[i];
                if (strcmp(hit.address, message.device.address) != 0)
                    continue;
                if (message.device.name[0])
                    stringutils::safeCopy(hit.name, message.device.name);
                if (message.device.rssiKnown)
                {
                    hit.rssi = message.device.rssi;
                    hit.rssiKnown = true;
                }
                return false;
            }
            if (view.hitCount < MAX_HITS)
                view.hits[view.hitCount++] = message.device;
            return false;
        case Reply::SEARCH_END:
            view.state = LinkState::IDLE;
            view.searchDone = true;
            return true;
        case Reply::CONNECT_STARTED:
            view.state = LinkState::CONNECTING;
            return false;
        case Reply::CONNECTED:
            if (view.state != LinkState::CONNECTED)
                view.deviceVolume = -1;
            view.state = LinkState::CONNECTED;
            view.device = message.device;
            view.attemptFailed = false;
            return false;
        case Reply::DISCONNECTED:
            view.attemptFailed = view.state != LinkState::CONNECTED;
            view.state = LinkState::IDLE;
            view.deviceVolume = -1;
            return true;
        case Reply::VOLUME_DONE:
            view.deviceVolume = message.level;
            return false;
        case Reply::DEVICE_VOLUME:
            view.deviceVolume = message.level;
            ++view.volumeReports;
            return false;
        case Reply::DISCONNECT_DONE:
        case Reply::FORGET_DONE:
            return true;
        case Reply::STATUS:
            if (message.state != LinkState::CONNECTED)
                view.deviceVolume = -1;
            view.state = message.state;
            view.device = message.device;
            return false;
        case Reply::FAILURE:
            stringutils::safeCopy(view.error, message.word);
            return false;
        default:
            return false;
        }
    }

    /**
     * @brief Gleicht Stumm, Abtastrate und Lautstärke des Senders mit den Wünschen des Radios ab, eine Zeile je Aufruf.
     *
     * STUMM AN geht vor Rate und Lautstärke, STUMM AUS nach ihnen. Der Sender wird so nie mit einer alten Rate oder Lautstärke laut.
     */
    class OutputSync
    {
    public:
        /** @brief Vergisst den gesendeten Stand. Nötig bei jeder neuen Sitzung und jeder neuen Verbindung, der Sender beginnt dann stumm und mit seiner gespeicherten Lautstärke. */
        void forget()
        {
            m_muteKnown = false;
            m_rate = 0;
            m_volume = -1;
        }

        /** @brief Der Sender hat sich nach einem gescheiterten Versuch selbst stumm geschaltet. */
        void noteMuted() { m_muteKnown = m_muted = true; }

        /** @brief Eine Meldung des Geräts gilt als gesendeter Stand, damit der Regler, der ihr folgt, sie nicht zurückschickt. */
        void noteReport(uint8_t level) { m_volume = toKnob(level); }

        /**
         * @brief Liefert die nächste fällige Zeile und merkt sie als gesendet.
         * @param muted Gewünschter Stummzustand
         * @param rate Gewünschte Abtastrate in Hz, außerhalb MIN_RATE bis MAX_RATE wird keine gesendet
         * @param volume Gewünschte Stellung des Reglers, -1 ohne Wunsch
         * @param line Ziel für die Zeile
         * @param isVolume Wird true, wenn die Zeile eine Lautstärke setzt
         * @return false, wenn nichts zu senden ist
         */
        template <size_t N>
        bool next(bool muted, uint32_t rate, int volume, char (&line)[N], bool &isVolume)
        {
            isVolume = false;
            if (muted && (!m_muteKnown || !m_muted))
            {
                m_muteKnown = m_muted = true;
                stringutils::safeCopy(line, "STUMM AN");
                return true;
            }
            if (rate >= MIN_RATE && rate <= MAX_RATE && rate != m_rate)
            {
                m_rate = rate;
                stringutils::safeFormat(line, "RATE %lu", static_cast<unsigned long>(rate));
                return true;
            }
            if (volume >= 0 && volume <= KNOB_MAX && volume != m_volume)
            {
                m_volume = volume;
                isVolume = true;
                stringutils::safeFormat(line, "LAUTSTAERKE %u", static_cast<unsigned>(toDevice(static_cast<uint8_t>(volume))));
                return true;
            }
            if (!muted && (!m_muteKnown || m_muted))
            {
                m_muteKnown = true;
                m_muted = false;
                stringutils::safeCopy(line, "STUMM AUS");
                return true;
            }
            return false;
        }

    private:
        bool m_muteKnown = false; ///< m_muted entspricht dem Sender
        bool m_muted = true;      ///< Zuletzt gesendeter Stummzustand
        uint32_t m_rate = 0;      ///< Zuletzt gesendete Abtastrate, 0 ohne
        int m_volume = -1;        ///< Zuletzt gesendete oder gemeldete Stellung des Reglers, -1 unbekannt
    };
}

#endif // BT_PROTOCOL_H

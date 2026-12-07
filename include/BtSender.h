#ifndef BT_SENDER_H
#define BT_SENDER_H

#include "BtProtocol.h"
#include <atomic>

/**
 * @brief Zugriff auf den I2C-Bus zum Bluetooth-Sender.
 */
class BtBusPort
{
public:
    virtual ~BtBusPort() = default;

    /**
     * @brief Liest size Byte vom Sender.
     * @return true, wenn der Sender geantwortet hat und alle Bytes da sind
     */
    virtual bool read(uint8_t *data, size_t size) = 0;

    /**
     * @brief Schreibt size Byte an den Sender.
     * @return true, wenn der Sender alle Bytes angenommen hat
     */
    virtual bool write(const uint8_t *data, size_t size) = 0;
};

/**
 * @brief Steuert den externen Bluetooth-Sender über den I2C-Bus.
 *
 * Der Sender bekommt den Ton über dieselben I2S-Leitungen wie Verstärker und DAC. Diese Klasse findet ihn am Bus, hält die Sitzung, führt seinen Zustand nach und überträgt Stumm, Abtastrate und Lautstärke.
 *
 * service() macht je Aufruf höchstens einen kurzen Buszugriff und wartet nie. Alle Methoden gehören in den Task der Hauptschleife, weil dort auch der Touch auf demselben Bus arbeitet. Ausnahmen sind isConnected() und setVolume().
 */
class BtSender
{
public:
    /** @brief Befehle der Bedienoberfläche. */
    enum class Command : uint8_t
    {
        SEARCH,     ///< Geräte suchen, rund neun Sekunden
        CONNECT,    ///< Mit der Adresse aus request() verbinden und das Gerät merken
        DISCONNECT, ///< Suche, Versuch oder Verbindung beenden, das Gerät bleibt gespeichert
        FORGET,     ///< Wie DISCONNECT, dazu das gespeicherte Gerät löschen
        TEST_TONE   ///< Kurzer Testton an das verbundene Gerät
    };

    /** @brief Antwort von request(). */
    enum class Request : uint8_t
    {
        ACCEPTED, ///< Übernommen, das Ergebnis steht danach in status()
        NO_SENDER, ///< Kein Sender am Bus
        BUSY,     ///< Zu viele offene Befehle
        INVALID   ///< Adresse fehlt oder ist ungültig
    };

    /** @brief Stand für die Anzeige. */
    struct Status
    {
        bool present = false;                  ///< Der Sender ist da und hat geantwortet
        char firmware[btproto::WORD_SIZE] = {}; ///< Firmwarestand des Senders
        btproto::LinkView link;                ///< Zustand, Gerät, Treffer und letzter Fehler
        uint32_t version = 0;                  ///< Zählt jede Änderung
    };

    /** @brief Zähler der Übertragung. */
    struct Stats
    {
        uint32_t reads = 0;         ///< Lesezugriffe bei gefundenem Sender
        uint32_t blocks = 0;        ///< Neue Datenblöcke
        uint32_t duplicates = 0;    ///< Wiederholte Datenblöcke, die Quittung ging verloren
        uint32_t invalid = 0;       ///< Gelesen, aber Prüfsumme oder Aufbau falsch
        uint32_t busErrors = 0;     ///< Lese- oder Schreibzugriff ohne Bestätigung
        uint32_t commands = 0;      ///< Gesendete Befehle samt Wiederholungen
        uint32_t timeouts = 0;      ///< Befehle ohne rechtzeitige Antwort
        uint32_t sessions = 0;      ///< Begonnene Sitzungen
    };

    /**
     * @brief Übergibt den Buszugriff und beginnt mit der Suche nach dem Sender.
     * @param port Buszugriff, muss so lange leben wie dieses Objekt
     * @param now millis()
     */
    void begin(BtBusPort &port, uint32_t now)
    {
        m_port = &port;
        m_nextAccessMs = now;
    }

    /**
     * @brief Führt den nächsten fälligen Buszugriff aus.
     * @param now millis()
     */
    void service(uint32_t now);

    /**
     * @brief Übergibt einen Befehl.
     * @param command Befehl
     * @param address Nur bei CONNECT: Adresse des Geräts
     */
    Request request(Command command, const char *address = nullptr);

    /** @brief Wunsch, den Bluetooth-Ton stumm zu schalten. Gilt auch für jede spätere Verbindung. */
    void setMuted(bool muted) { m_wantMuted = muted; }

    /** @brief Abtastrate des laufenden Tons in Hz, 0 ohne. */
    void setRate(uint32_t rate) { m_wantRate = rate; }

    /** @brief Stellung des Reglers 0 bis 100 als Gerätelautstärke. Wirkt nur bei verbundenem Gerät, das seine Lautstärke schon gemeldet hat. Aus jedem Task. */
    void setVolume(uint8_t volume);

    /** @brief Fragt den Sender seltener ab, für die Zeit mit ausgeschaltetem Display. */
    void setRelaxed(bool relaxed) { m_relaxed = relaxed; }

    /** @brief Ein Gerät ist verbunden. Aus jedem Task. */
    bool isConnected() const { return m_connected.load(std::memory_order_relaxed); }

    const Status &status() const { return m_status; } ///< Aktueller Stand
    const Stats &stats() const { return m_stats; }    ///< Zähler der Übertragung

private:
    /** @brief Herkunft des Befehls, auf dessen Antwort gewartet wird. */
    enum class Pending : uint8_t
    {
        NONE,     ///< Kein Befehl unterwegs
        HELLO,    ///< HALLO
        STATUS,   ///< STATUS
        SYNC,     ///< Stumm oder Rate
        VOLUME,   ///< Lautstärke
        ORDER,    ///< Befehl der Oberfläche
        DIAGNOSE  ///< Zähler des Radios
    };

    /** @brief Wartender Befehl der Oberfläche. */
    struct Order
    {
        char line[btlink::COMMAND_TEXT + 1]; ///< Fertige Befehlszeile
    };

    static constexpr size_t MAX_ORDERS = 4; ///< Plätze für Befehle der Oberfläche

    void readBlock(uint32_t now);
    void sendAck(uint32_t now);
    bool sendNext(uint32_t now);
    bool transmit(uint32_t now);
    uint32_t answerTimeout() const;
    void handleLine(const char *line);
    void startSession(const char *firmware);
    void noteFailure(uint32_t now, uint32_t &counter);
    void lose(uint32_t now);
    void changed() { ++m_status.version; }

    BtBusPort *m_port = nullptr;            ///< Buszugriff
    btlink::Inbox m_inbox;                  ///< Prüft die Blöcke des Senders
    btproto::LineReader m_reader;           ///< Setzt Zeilen aus den Blöcken zusammen
    btproto::OutputSync m_sync;             ///< Abgleich von Stumm, Rate und Lautstärke
    Status m_status;                        ///< Stand für die Anzeige
    Stats m_stats;                          ///< Zähler der Übertragung
    std::atomic<bool> m_connected{false};   ///< Ein Gerät ist verbunden

    bool m_linked = false;          ///< Der Sender liefert gültige Blöcke
    bool m_relaxed = false;         ///< Selten abfragen
    bool m_ackPending = false;      ///< Der letzte Block ist noch zu quittieren
    bool m_expectData = false;      ///< Der nächste Lesezugriff holt gleich einen ganzen Block
    bool m_needHello = false;       ///< HALLO ist zu senden
    bool m_needStatus = false;      ///< STATUS ist zu senden
    bool m_wantMuted = true;        ///< Wunsch: stumm
    uint32_t m_wantRate = 0;        ///< Wunsch: Abtastrate in Hz
    std::atomic<int> m_wantVolume{-1}; ///< Wunsch: Stellung des Reglers, -1 ohne
    uint32_t m_nextAccessMs = 0;    ///< Frühester nächster Buszugriff
    uint32_t m_lastGoodMs = 0;      ///< Letzter gültiger Block
    uint32_t m_nextDiagnoseMs = 0;  ///< Nächste Meldung der Zähler
    uint8_t m_badBlock[btlink::EMPTY_SIZE] = {}; ///< Anfang des letzten Blocks mit falscher Prüfsumme oder falschem Aufbau
    uint8_t m_badSize = 0;          ///< Länge dieses Lesezugriffs, 0 ohne neue Probe
    uint8_t m_failures = 0;         ///< Fehler hintereinander

    Pending m_pending = Pending::NONE;                 ///< Befehl, auf dessen Antwort gewartet wird
    char m_pendingLine[btlink::COMMAND_TEXT + 1] = {}; ///< Seine Zeile, für Wiederholungen
    uint32_t m_pendingSinceMs = 0;                     ///< Zeitpunkt der letzten Übertragung
    uint8_t m_attempts = 0;                            ///< Übertragungen dieses Befehls
    Order m_orders[MAX_ORDERS] = {};                   ///< Befehle der Oberfläche
    size_t m_orderHead = 0;                            ///< Ältester Eintrag
    size_t m_orderCount = 0;                           ///< Belegte Einträge
};

extern BtSender g_btSender; ///< Einziger Sender, angelegt und bedient in main.cpp

#endif // BT_SENDER_H

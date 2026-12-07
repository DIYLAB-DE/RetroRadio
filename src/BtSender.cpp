#include "BtSender.h"

using namespace btproto;

namespace
{
    constexpr uint32_t PROBE_INTERVAL_MS = 2000;     ///< Suche nach einem fehlenden Sender
    constexpr uint32_t IDLE_INTERVAL_MS = 50;        ///< Abfrage ohne neue Daten
    constexpr uint32_t RELAXED_INTERVAL_MS = 500;    ///< Abfrage bei ausgeschaltetem Display
    constexpr uint32_t TURNAROUND_MS = 12;           ///< Der Sender stellt den nächsten Block binnen 5 bis 10 ms bereit
    constexpr uint32_t RETRY_INTERVAL_MS = 40;       ///< Pause nach einem Fehler
    constexpr uint32_t LOST_AFTER_MS = 1500;         ///< So lange ohne gültigen Block gilt der Sender als fehlend
    constexpr uint8_t LOST_AFTER_FAILURES = 10;      ///< Und so viele Fehler hintereinander
    constexpr uint32_t ORDER_TIMEOUT_MS = 1500;      ///< Danach wird ein Befehl der Oberfläche wiederholt. Beim Verbinden kann der Sender einige hundert Millisekunden beschäftigt sein
    constexpr uint32_t SYNC_TIMEOUT_MS = 400;        ///< Ebenso für alles andere. Diese Befehle dürfen beliebig oft ankommen
    constexpr uint8_t MAX_ATTEMPTS = 6;              ///< Übertragungen je Befehl
    constexpr uint32_t DIAGNOSE_INTERVAL_MS = 10000; ///< Abstand der Zählermeldung an das Log des Senders
    constexpr uint32_t DIAGNOSE_SAMPLE_MS = 2000;    ///< Abstand der Proben fehlerhafter Lesezugriffe

    /** @brief true, sobald now den Zeitpunkt due erreicht hat, auch über den Überlauf von millis() hinweg. */
    bool reached(uint32_t now, uint32_t due)
    {
        return static_cast<int32_t>(now - due) >= 0;
    }
}

/**
 * @brief Führt den nächsten fälligen Buszugriff aus
 */
void BtSender::service(uint32_t now)
{
    if (!m_port || !reached(now, m_nextAccessMs))
        return;
    if (m_ackPending)
    {
        sendAck(now);
        return;
    }
    if (m_linked && sendNext(now))
        return;
    readBlock(now);
}

/**
 * @brief Liest einen Block und wertet ihn aus
 */
void BtSender::readBlock(uint32_t now)
{
    uint8_t data[btlink::BLOCK_SIZE];
    const size_t size = m_expectData ? btlink::BLOCK_SIZE : btlink::EMPTY_SIZE;
    if (m_linked)
        ++m_stats.reads;
    if (!m_port->read(data, size))
    {
        noteFailure(now, m_stats.busErrors);
        return;
    }

    bool newSession = false;
    const btlink::BlockResult result = m_inbox.accept(data, size, newSession);
    if (result == btlink::BlockResult::Invalid)
    {
        memcpy(m_badBlock, data, sizeof(m_badBlock));
        m_badSize = static_cast<uint8_t>(size);
        // Der nächste Versuch holt den ganzen Block, falls nur der kurze Zugriff aus dem Tritt ist.
        m_expectData = true;
        noteFailure(now, m_stats.invalid);
        return;
    }

    m_failures = 0;
    m_lastGoodMs = now;
    if (newSession)
        m_reader.reset();
    if (!m_linked)
    {
        m_linked = true;
        m_needHello = true;
        m_nextDiagnoseMs = now + DIAGNOSE_INTERVAL_MS;
    }

    switch (result)
    {
    case btlink::BlockResult::Truncated:
        m_expectData = true;
        m_nextAccessMs = now + TURNAROUND_MS;
        break;
    case btlink::BlockResult::Data:
        ++m_stats.blocks;
        m_ackPending = true;
        for (size_t i = 0; i < m_inbox.length(); ++i)
        {
            if (m_reader.push(static_cast<char>(m_inbox.payload()[i])))
                handleLine(m_reader.line());
        }
        break;
    case btlink::BlockResult::Duplicate:
        ++m_stats.duplicates;
        m_ackPending = true;
        break;
    default:
        m_expectData = false;
        m_nextAccessMs = now + (m_pending != Pending::NONE ? TURNAROUND_MS : m_relaxed ? RELAXED_INTERVAL_MS : IDLE_INTERVAL_MS);
        break;
    }
}

/**
 * @brief Quittiert den zuletzt gelesenen Block
 */
void BtSender::sendAck(uint32_t now)
{
    uint8_t frame[btlink::ACK_SIZE];
    const size_t size = m_inbox.buildAck(frame);
    if (!m_port->write(frame, size))
    {
        noteFailure(now, m_stats.busErrors);
        return;
    }
    m_ackPending = false;
    m_expectData = true;
    m_nextAccessMs = now + TURNAROUND_MS;
}

/**
 * @brief Sendet den nächsten fälligen Befehl oder wiederholt den unbeantworteten
 * @return true, wenn der Bus benutzt wurde
 */
bool BtSender::sendNext(uint32_t now)
{
    if (m_pending != Pending::NONE)
    {
        if (now - m_pendingSinceMs < answerTimeout())
            return false;
        ++m_stats.timeouts;
        // Die Zähler sind nur fürs Log, dafür wartet kein anderer Befehl.
        if (m_pending == Pending::DIAGNOSE)
        {
            m_pending = Pending::NONE;
            return false;
        }
        if (m_attempts < MAX_ATTEMPTS)
            return transmit(now);

        // Ein Sender, der Blöcke liefert, aber keine Befehle beantwortet, bekommt eine neue Sitzung.
        const bool hello = m_pending == Pending::HELLO;
        m_pending = Pending::NONE;
        if (hello)
            lose(now);
        else
            m_needHello = true;
        return hello;
    }

    char line[btlink::COMMAND_TEXT + 1];
    bool isVolume = false;
    if (m_needHello)
    {
        m_needHello = false;
        m_pending = Pending::HELLO;
        stringutils::safeCopy(line, "HALLO");
    }
    else if (!m_status.present)
        return false;
    else if (m_needStatus)
    {
        m_needStatus = false;
        m_pending = Pending::STATUS;
        stringutils::safeCopy(line, "STATUS");
    }
    else if (m_sync.next(m_wantMuted, m_wantRate, m_connected.load(std::memory_order_relaxed) ? m_wantVolume.load() : -1, line, isVolume))
        m_pending = isVolume ? Pending::VOLUME : Pending::SYNC;
    else if (m_orderCount > 0)
    {
        stringutils::safeCopy(line, m_orders[m_orderHead].line);
        m_orderHead = (m_orderHead + 1) % MAX_ORDERS;
        --m_orderCount;
        m_pending = Pending::ORDER;
        m_status.link.error[0] = '\0';
        m_status.link.attemptFailed = false;
        changed();
    }
    else if (reached(now, m_nextDiagnoseMs))
    {
        m_pending = Pending::DIAGNOSE;
        if (m_badSize > 0)
        {
            // Probe eines fehlerhaften Lesezugriffs: Länge und erste Bytes
            stringutils::safeFormat(line, "RADIO ROH %u %02X%02X%02X%02X%02X%02X", static_cast<unsigned>(m_badSize), m_badBlock[0], m_badBlock[1], m_badBlock[2], m_badBlock[3], m_badBlock[4], m_badBlock[5]);
            m_badSize = 0;
            m_nextDiagnoseMs = now + DIAGNOSE_SAMPLE_MS;
            stringutils::safeCopy(m_pendingLine, line);
            m_attempts = 0;
            return transmit(now);
        }
        m_nextDiagnoseMs = now + DIAGNOSE_INTERVAL_MS;
        // Gelesene Blöcke, Wiederholungen, Prüfsummenfehler, Busfehler, ausgebliebene Antworten. Die Zähler laufen im Text über, damit er kurz bleibt.
        stringutils::safeFormat(line, "RADIO %u %u %u %u %u", static_cast<unsigned>(m_stats.reads % 100000), static_cast<unsigned>(m_stats.duplicates % 1000),
                                static_cast<unsigned>(m_stats.invalid % 1000), static_cast<unsigned>(m_stats.busErrors % 1000), static_cast<unsigned>(m_stats.timeouts % 1000));
    }
    else
        return false;

    stringutils::safeCopy(m_pendingLine, line);
    m_attempts = 0;
    return transmit(now);
}

/**
 * @brief Wartezeit auf die Antwort des laufenden Befehls
 */
uint32_t BtSender::answerTimeout() const
{
    return m_pending == Pending::ORDER ? ORDER_TIMEOUT_MS : SYNC_TIMEOUT_MS;
}

/**
 * @brief Überträgt m_pendingLine
 * @return true, der Bus wurde benutzt
 */
bool BtSender::transmit(uint32_t now)
{
    uint8_t frame[btlink::FRAME_SIZE];
    const size_t size = btlink::buildCommand(m_pendingLine, frame);
    ++m_attempts;
    ++m_stats.commands;
    m_pendingSinceMs = now;
    if (size == 0)
    {
        m_pending = Pending::NONE;
        return false;
    }
    if (!m_port->write(frame, size))
    {
        // Nicht angenommen: gleich nach der Pause erneut, ohne die Wartezeit auf eine Antwort.
        m_pendingSinceMs = now - answerTimeout() + RETRY_INTERVAL_MS;
        noteFailure(now, m_stats.busErrors);
        return true;
    }
    m_expectData = true;
    m_nextAccessMs = now + TURNAROUND_MS;
    return true;
}

/**
 * @brief Wertet eine vollständige Zeile des Senders aus
 */
void BtSender::handleLine(const char *line)
{
    Message message;
    if (!parse(line, message))
        return;

    // Eine Meldung des Geräts von vor der Bestätigung eines gesendeten Werts ist überholt.
    if (message.kind == Reply::DEVICE_VOLUME && m_pending == Pending::VOLUME)
        return;
    if (message.kind == Reply::HELLO)
    {
        startSession(message.word);
        return;
    }
    // Vor der Begrüßung gelesene Zeilen gehören zu einer früheren Sitzung.
    if (!m_status.present)
        return;

    const Pending answered = isAnswer(message.kind) ? m_pending : Pending::NONE;
    if (isAnswer(message.kind))
        m_pending = Pending::NONE;
    // Nur Ablehnungen auf Befehle der Oberfläche sind dort als Fehler zu zeigen.
    if (message.kind == Reply::FAILURE && answered != Pending::ORDER)
        return;

    const bool wasConnected = m_status.link.state == LinkState::CONNECTED;
    if (apply(m_status.link, message))
        m_needStatus = true;
    const bool connected = m_status.link.state == LinkState::CONNECTED;
    m_connected.store(connected, std::memory_order_relaxed);

    // Jede Verbindung beginnt im Sender stumm, der ganze Stand geht danach erneut hinaus.
    if (connected && !wasConnected)
        m_sync.forget();
    if (message.kind == Reply::DISCONNECTED && !wasConnected)
        m_sync.noteMuted();
    // Der Regler übernimmt zuerst die Meldung des Geräts, ein Wunsch von vorher würde dessen gespeicherte Lautstärke überschreiben.
    if (connected != wasConnected)
        m_wantVolume = -1;
    if (message.kind == Reply::DEVICE_VOLUME)
    {
        m_sync.noteReport(message.level);
        m_wantVolume = toKnob(message.level);
    }
    if (message.kind != Reply::DIAGNOSE_DONE)
        changed();
}

/**
 * @brief Beginnt die Sitzung mit einem gefundenen oder neu gestarteten Sender
 */
void BtSender::startSession(const char *firmware)
{
    ++m_stats.sessions;
    m_pending = Pending::NONE;
    m_needHello = false;
    m_needStatus = true;
    m_sync.forget();
    m_wantVolume = -1;
    m_connected.store(false, std::memory_order_relaxed);
    m_status.present = true;
    stringutils::safeCopy(m_status.firmware, firmware);
    m_status.link = LinkView();
    changed();
}

/**
 * @brief Zählt einen Fehler und gibt den Sender nach zu vielen Fehlern auf
 */
void BtSender::noteFailure(uint32_t now, uint32_t &counter)
{
    if (!m_linked)
    {
        m_expectData = false;
        m_nextAccessMs = now + PROBE_INTERVAL_MS;
        return;
    }
    ++counter;
    if (m_failures < 255)
        ++m_failures;
    m_nextAccessMs = now + RETRY_INTERVAL_MS;
    if (m_failures >= LOST_AFTER_FAILURES && now - m_lastGoodMs >= LOST_AFTER_MS)
        lose(now);
}

/**
 * @brief Der Sender fehlt: setzt den Stand zurück und sucht ihn in größeren Abständen
 */
void BtSender::lose(uint32_t now)
{
    m_linked = false;
    m_ackPending = false;
    m_expectData = false;
    m_needHello = false;
    m_needStatus = false;
    m_pending = Pending::NONE;
    m_orderCount = 0;
    m_failures = 0;
    m_wantVolume = -1;
    m_inbox.reset();
    m_reader.reset();
    m_sync.forget();
    m_connected.store(false, std::memory_order_relaxed);
    m_status.present = false;
    m_status.firmware[0] = '\0';
    m_status.link = LinkView();
    changed();
    m_nextAccessMs = now + PROBE_INTERVAL_MS;
}

/**
 * @brief Übergibt einen Befehl der Oberfläche
 */
BtSender::Request BtSender::request(Command command, const char *address)
{
    if (!m_status.present)
        return Request::NO_SENDER;
    if (m_orderCount >= MAX_ORDERS)
        return Request::BUSY;

    Order order = {};
    switch (command)
    {
    case Command::SEARCH:
        stringutils::safeCopy(order.line, "SUCHE");
        break;
    case Command::CONNECT:
    {
        char checked[ADDRESS_SIZE];
        const char *end = address ? readAddress(address, checked) : nullptr;
        if (!end || *end != '\0')
            return Request::INVALID;
        stringutils::safeFormat(order.line, "VERBINDE %s", checked);
        break;
    }
    case Command::DISCONNECT:
        stringutils::safeCopy(order.line, "TRENNE");
        break;
    case Command::FORGET:
        stringutils::safeCopy(order.line, "VERGISS");
        break;
    case Command::TEST_TONE:
        stringutils::safeCopy(order.line, "TESTTON");
        break;
    }
    m_orders[(m_orderHead + m_orderCount) % MAX_ORDERS] = order;
    ++m_orderCount;
    return Request::ACCEPTED;
}

/**
 * @brief Übernimmt die Stellung des Reglers als Wunschlautstärke des Geräts
 */
void BtSender::setVolume(uint8_t volume)
{
    if (m_connected.load(std::memory_order_relaxed) && m_status.link.volumeReports > 0 && m_status.link.deviceVolume >= 0)
        m_wantVolume = volume > KNOB_MAX ? KNOB_MAX : volume;
}

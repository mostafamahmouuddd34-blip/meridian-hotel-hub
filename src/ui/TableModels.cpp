#include "ui/TableModels.h"
#include "domain/Pricing.h"
#include "ui/Theme.h"
#include <QFont>
#include <algorithm>

// ================================================================= RowTableModel
RowTableModel::RowTableModel(const QStringList &headers, QObject *parent) : QAbstractTableModel(parent), m_headers(headers) {}

void RowTableModel::setRows(const QVector<Row> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

int RowTableModel::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : m_rows.size(); }
int RowTableModel::columnCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : m_headers.size(); }

QVariant RowTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return {};
    const Row &r = m_rows.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case Qt::ToolTipRole:
        return r.cells.value(index.column());
    case Qt::TextAlignmentRole:
        return QVariant::fromValue(Qt::AlignVCenter | (m_right.contains(index.column()) ? Qt::AlignRight : Qt::AlignLeft));
    case Qt::ForegroundRole:
        if (r.colors.contains(index.column()))
            return r.colors.value(index.column());
        break;
    case Qt::FontRole:
        if (r.bold || index.column() == 0) {
            QFont f;
            f.setWeight(index.column() == 0 ? QFont::DemiBold : QFont::Bold);
            return f;
        }
        break;
    case Qt::UserRole:
        return r.id;
    }
    return {};
}

QVariant RowTableModel::headerData(int section, Qt::Orientation o, int role) const
{
    if (o == Qt::Horizontal && role == Qt::DisplayRole)
        return m_headers.value(section);
    if (o == Qt::Horizontal && role == Qt::TextAlignmentRole)
        return QVariant::fromValue(Qt::AlignVCenter | (m_right.contains(section) ? Qt::AlignRight : Qt::AlignLeft));
    return {};
}

// ================================================================= OptionDraftModel
OptionDraftModel::OptionDraftModel(QObject *parent) : QAbstractTableModel(parent) {}

void OptionDraftModel::setOptions(const QVector<HotelOption> &options)
{
    beginResetModel();
    m_options = options;
    m_dirty.clear();
    m_removed.clear();
    endResetModel();
}

void OptionDraftModel::appendOptions(const QVector<HotelOption> &options)
{
    if (options.isEmpty())
        return;
    beginInsertRows({}, m_options.size(), m_options.size() + options.size() - 1);
    for (const auto &o : options) {
        m_dirty.insert(m_options.size());
        m_options << o;
    }
    endInsertRows();
    emit edited();
}

void OptionDraftModel::addBlankRow(int eventId)
{
    HotelOption o;
    o.eventId = eventId;
    o.validUntil = QDate::currentDate().addDays(7);
    appendOptions({o});
}

void OptionDraftModel::removeRowAt(int row)
{
    if (row < 0 || row >= m_options.size() || m_options.at(row).submitted)
        return;
    beginRemoveRows({}, row, row);
    if (m_options.at(row).id > 0)
        m_removed << m_options.at(row).id;
    m_options.removeAt(row);
    QSet<int> shifted;
    for (int r : std::as_const(m_dirty)) {
        if (r < row) shifted.insert(r);
        else if (r > row) shifted.insert(r - 1);
    }
    m_dirty = shifted;
    endRemoveRows();
    emit edited();
}

QVector<int> OptionDraftModel::dirtyRows() const
{
    QVector<int> v(m_dirty.begin(), m_dirty.end());
    std::sort(v.begin(), v.end());
    return v;
}

void OptionDraftModel::markSaved()
{
    m_dirty.clear();
    m_removed.clear();
    emit dataChanged(index(0, 0), index(rowCount() - 1, ColumnCount - 1));
}

int OptionDraftModel::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : m_options.size(); }
int OptionDraftModel::columnCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : ColumnCount; }

QVariant OptionDraftModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return {};
    const HotelOption &o = m_options.at(index.row());
    const bool edit = role == Qt::EditRole;
    if (role == Qt::DisplayRole || edit) {
        switch (index.column()) {
        case Hotel: return o.hotel;
        case Stars: return edit ? QVariant(o.stars) : QVariant(Theme::stars(o.stars));
        case Distance: return edit ? QVariant(o.distanceKm) : QVariant(QStringLiteral("%1 km").arg(o.distanceKm, 0, 'f', 1));
        case Room: return o.roomType;
        case Board: return o.board;
        case Net: return edit ? QVariant(o.netRate) : QVariant(Theme::money(o.netRate, 2));
        case Rooms: return o.roomsAvailable;
        case ValidUntil: return edit ? QVariant(o.validUntil) : QVariant(Theme::date(o.validUntil));
        case Ref: return o.gtbedsRef;
        case Cancellation: return o.cancellation;
        case Status:
            if (o.submitted) return QStringLiteral("Submitted");
            if (m_dirty.contains(index.row())) return QStringLiteral("Unsaved");
            return QStringLiteral("Draft");
        }
    }
    if (role == Qt::TextAlignmentRole && (index.column() == Net || index.column() == Rooms || index.column() == Distance))
        return QVariant::fromValue(Qt::AlignVCenter | Qt::AlignRight);
    if (role == Qt::ForegroundRole) {
        if (index.column() == Status)
            return o.submitted ? Theme::Green : (m_dirty.contains(index.row()) ? Theme::RedText : Theme::Brass);
        if (index.column() == ValidUntil && o.validUntil.isValid() && QDate::currentDate().daysTo(o.validUntil) <= 2)
            return Theme::RedText;
        if (index.column() == Net || index.column() == Ref)
            return Theme::Brass;   // GTBeds data
    }
    if (role == Qt::ToolTipRole && o.submitted)
        return QStringLiteral("Submitted to Sales; cannot be edited.");
    return {};
}

bool OptionDraftModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid() || role != Qt::EditRole)
        return false;
    HotelOption &o = m_options[index.row()];
    if (o.submitted)
        return false;
    switch (index.column()) {
    case Hotel: o.hotel = value.toString().trimmed(); break;
    case Stars: o.stars = qBound(1, value.toInt(), 5); break;
    case Distance: o.distanceKm = qMax(0.0, value.toDouble()); break;
    case Room: o.roomType = value.toString().trimmed(); break;
    case Board: o.board = value.toString().trimmed().toUpper(); break;
    case Net: o.netRate = qMax(0.0, value.toDouble()); break;
    case Rooms: o.roomsAvailable = qMax(0, value.toInt()); break;
    case ValidUntil: o.validUntil = value.toDate(); break;
    case Ref: o.gtbedsRef = value.toString().trimmed(); break;
    case Cancellation: o.cancellation = value.toString().trimmed(); break;
    default: return false;
    }
    m_dirty.insert(index.row());
    emit dataChanged(this->index(index.row(), 0), this->index(index.row(), ColumnCount - 1));
    emit edited();
    return true;
}

Qt::ItemFlags OptionDraftModel::flags(const QModelIndex &index) const
{
    if (!index.isValid())
        return Qt::NoItemFlags;
    Qt::ItemFlags f = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
    if (!m_options.at(index.row()).submitted && index.column() != Status)
        f |= Qt::ItemIsEditable;
    return f;
}

QVariant OptionDraftModel::headerData(int section, Qt::Orientation o, int role) const
{
    static const QStringList h{QStringLiteral("Hotel"), QStringLiteral("Stars"), QStringLiteral("Distance"),
                               QStringLiteral("Room type"), QStringLiteral("Board"), QStringLiteral("Net / night"),
                               QStringLiteral("Rooms"), QStringLiteral("Rate valid until"), QStringLiteral("GTBeds ref"),
                               QStringLiteral("Cancellation policy"), QStringLiteral("Status")};
    if (o == Qt::Horizontal && role == Qt::DisplayRole)
        return h.value(section);
    return {};
}

// ================================================================= QuoteLinesModel
QuoteLinesModel::QuoteLinesModel(QObject *parent) : QAbstractTableModel(parent) {}

void QuoteLinesModel::setOptions(const QVector<HotelOption> &options, int nights, int roomsNeeded)
{
    beginResetModel();
    m_lines.clear();
    m_nights = qMax(1, nights);
    int remaining = roomsNeeded;
    for (const auto &o : options) {
        Line l;
        l.option = o;
        l.rooms = qMax(0, qMin(o.roomsAvailable, remaining));
        l.include = l.rooms > 0;
        remaining -= l.rooms;
        m_lines << l;
    }
    endResetModel();
    emit totalsChanged();
}

void QuoteLinesModel::applyQuotation(const Quotation &q)
{
    if (q.id == 0)
        return;
    beginResetModel();
    for (auto &l : m_lines) {
        l.include = false;
        for (const auto &ql : q.lines) {
            if (ql.optionId == l.option.id) {
                l.include = true;
                l.rooms = ql.rooms;
                l.markup = ql.markupPct;
                l.checkIn = ql.checkIn;
                l.checkOut = ql.checkOut;
            }
        }
    }
    endResetModel();
    emit totalsChanged();
}

void QuoteLinesModel::setAllMarkups(double pct)
{
    for (auto &l : m_lines)
        l.markup = pct;
    emit dataChanged(index(0, 0), index(rowCount() - 1, ColumnCount - 1));
    emit totalsChanged();
}

QVector<QuoteLineInput> QuoteLinesModel::inputs() const
{
    QVector<QuoteLineInput> out;
    for (const auto &l : m_lines)
        if (l.include)
            out << QuoteLineInput{l.option.id, l.rooms, l.markup, l.checkIn, l.checkOut};
    return out;
}

QVector<QuotationLine> QuoteLinesModel::lines() const
{
    QVector<QuotationLine> out;
    for (const auto &l : m_lines) {
        if (!l.include)
            continue;
        QuotationLine q;
        q.optionId = l.option.id;
        q.hotel = l.option.hotel;
        q.roomType = l.option.roomType;
        q.board = l.option.board;
        q.stars = l.option.stars;
        q.rooms = l.rooms;
        q.markupPct = l.markup;
        q.netRate = l.option.netRate;
        q.clientRate = Pricing::clientRate(l.option.netRate, l.markup);
        q.checkIn = l.checkIn;
        q.checkOut = l.checkOut;
        out << q;
    }
    return out;
}

int QuoteLinesModel::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : m_lines.size(); }
int QuoteLinesModel::columnCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : ColumnCount; }

QVariant QuoteLinesModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return {};
    const Line &l = m_lines.at(index.row());
    const double rate = Pricing::clientRate(l.option.netRate, l.markup);
    if (role == Qt::CheckStateRole && index.column() == Include)
        return l.include ? Qt::Checked : Qt::Unchecked;
    if (role == Qt::DisplayRole || role == Qt::EditRole) {
        const bool edit = role == Qt::EditRole;
        switch (index.column()) {
        case Include: return {};
        case Hotel: return QStringLiteral("%1  %2").arg(l.option.hotel, Theme::stars(l.option.stars));
        case RoomBoard: return QStringLiteral("%1, %2, %3 km").arg(l.option.roomType, l.option.board).arg(l.option.distanceKm, 0, 'f', 1);
        case Net: return Theme::money(l.option.netRate, 2);
        case Rooms: return edit ? QVariant(l.rooms) : QVariant(QStringLiteral("%1 of %2").arg(l.rooms).arg(l.option.roomsAvailable));
        case Markup: return edit ? QVariant(l.markup) : QVariant(Theme::percent(l.markup));
        case ClientRate: return Theme::money(rate, 2);
        case LineTotal: return l.include ? Theme::money(Pricing::lineSell(rate, l.rooms, l.nights(m_nights)), 0) : QStringLiteral("—");
        }
    }
    if (role == Qt::TextAlignmentRole && index.column() >= Net)
        return QVariant::fromValue(Qt::AlignVCenter | Qt::AlignRight);
    if (role == Qt::ForegroundRole) {
        if (!l.include) return Theme::Muted;
        if (index.column() == Net) return Theme::Brass;
        if (index.column() == Rooms && l.rooms > l.option.roomsAvailable) return Theme::RedText;
    }
    if (role == Qt::ToolTipRole && index.column() == Rooms && l.rooms > l.option.roomsAvailable)
        return QStringLiteral("More rooms than GTBeds showed as available.");
    return {};
}

bool QuoteLinesModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid())
        return false;
    Line &l = m_lines[index.row()];
    if (role == Qt::CheckStateRole && index.column() == Include) {
        l.include = value.toInt() == Qt::Checked;
        if (l.include && l.rooms == 0)
            l.rooms = qMax(1, l.option.roomsAvailable);
    } else if (role == Qt::EditRole && index.column() == Rooms) {
        l.rooms = qMax(0, value.toInt());
        l.include = l.rooms > 0;
    } else if (role == Qt::EditRole && index.column() == Markup) {
        l.markup = qBound(0.0, value.toDouble(), 500.0);
    } else {
        return false;
    }
    emit dataChanged(this->index(index.row(), 0), this->index(index.row(), ColumnCount - 1));
    emit totalsChanged();
    return true;
}

Qt::ItemFlags QuoteLinesModel::flags(const QModelIndex &index) const
{
    if (!index.isValid())
        return Qt::NoItemFlags;
    Qt::ItemFlags f = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
    if (index.column() == Include) f |= Qt::ItemIsUserCheckable;
    if (index.column() == Rooms || index.column() == Markup) f |= Qt::ItemIsEditable;
    return f;
}

QVariant QuoteLinesModel::headerData(int section, Qt::Orientation o, int role) const
{
    static const QStringList h{QStringLiteral("Include"), QStringLiteral("Hotel"), QStringLiteral("Room, board, distance"),
                               QStringLiteral("Net / night"), QStringLiteral("Rooms"), QStringLiteral("Markup"),
                               QStringLiteral("Client rate"), QStringLiteral("Line total")};
    if (o == Qt::Horizontal && role == Qt::DisplayRole)
        return h.value(section);
    return {};
}

#pragma once
// QAbstractTableModel models used by the views. Views never touch SQL.
#include "domain/Entities.h"
#include <QAbstractTableModel>
#include <QColor>
#include <QHash>
#include <QSet>

// Generic read-only table: rows of display values, an id per row, optional cell colours.
class RowTableModel : public QAbstractTableModel {
    Q_OBJECT
public:
    struct Row {
        QVariantList cells;
        int id = 0;
        QHash<int, QColor> colors;   // column -> text colour
        bool bold = false;
    };
    explicit RowTableModel(const QStringList &headers, QObject *parent = nullptr);
    void setRows(const QVector<Row> &rows);
    void setRightAligned(const QSet<int> &columns) { m_right = columns; }
    int idAt(int row) const { return row >= 0 && row < m_rows.size() ? m_rows.at(row).id : 0; }
    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation o, int role) const override;
private:
    QStringList m_headers;
    QVector<Row> m_rows;
    QSet<int> m_right;
};

// Editable hotel options for one event (Operations). Submitted rows are read-only.
class OptionDraftModel : public QAbstractTableModel {
    Q_OBJECT
public:
    enum Column { Hotel, Stars, Distance, Room, Board, Net, Rooms, ValidUntil, Ref, Cancellation, Status, ColumnCount };
    explicit OptionDraftModel(QObject *parent = nullptr);
    void setOptions(const QVector<HotelOption> &options);
    void appendOptions(const QVector<HotelOption> &options);   // e.g. from a GTBeds CSV import (unsaved)
    void addBlankRow(int eventId);
    void removeRowAt(int row);
    const QVector<HotelOption> &options() const { return m_options; }
    bool isDirty(int row) const { return m_dirty.contains(row); }
    QVector<int> dirtyRows() const;
    QVector<int> removedIds() const { return m_removed; }
    void markSaved();
    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role) override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    QVariant headerData(int section, Qt::Orientation o, int role) const override;
signals:
    void edited();
private:
    QVector<HotelOption> m_options;
    QSet<int> m_dirty;
    QVector<int> m_removed;
};

// Quotation builder lines (Sales): include / rooms / markup per submitted option, live totals.
class QuoteLinesModel : public QAbstractTableModel {
    Q_OBJECT
public:
    enum Column { Include, Hotel, RoomBoard, Net, Rooms, Markup, ClientRate, LineTotal, ColumnCount };
    explicit QuoteLinesModel(QObject *parent = nullptr);
    void setOptions(const QVector<HotelOption> &options, int nights, int roomsNeeded);
    void applyQuotation(const Quotation &q);   // pre-fill from an existing quotation
    void setAllMarkups(double pct);
    QVector<QuoteLineInput> inputs() const;    // included lines only
    QVector<QuotationLine> lines() const;      // included lines with rates
    int nights() const { return m_nights; }
    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role) override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    QVariant headerData(int section, Qt::Orientation o, int role) const override;
signals:
    void totalsChanged();
private:
    struct Line {
        HotelOption option;
        bool include = false;
        int rooms = 0;
        double markup = 15;
        QDate checkIn, checkOut;   // kept from a saved quotation; empty = the event's dates
        int nights(int eventNights) const { return checkIn.isValid() && checkOut > checkIn ? checkIn.daysTo(checkOut) : eventNights; }
    };
    QVector<Line> m_lines;
    int m_nights = 1;
};

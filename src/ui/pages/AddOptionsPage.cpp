#include "ui/pages/AddOptionsPage.h"
#include "application/GtbedsImport.h"
#include "ui/Theme.h"
#include <QComboBox>
#include <QDateEdit>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHeaderView>
#include <QListWidget>
#include <QSpinBox>
#include <QStyledItemDelegate>
#include <QTableView>

namespace {
// Editors for the option table: board picker, stars 1-5, money, dates.
class OptionDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &opt, const QModelIndex &index) const override
    {
        switch (index.column()) {
        case OptionDraftModel::Board: {
            auto *c = new QComboBox(parent);
            c->addItems({QStringLiteral("RO"), QStringLiteral("BB"), QStringLiteral("HB"), QStringLiteral("FB")});
            c->setToolTip(QStringLiteral("RO room only, BB breakfast, HB half board, FB full board"));
            return c;
        }
        case OptionDraftModel::Stars: {
            auto *s = new QSpinBox(parent);
            s->setRange(1, 5);
            return s;
        }
        case OptionDraftModel::Net: {
            auto *d = new QDoubleSpinBox(parent);
            d->setRange(0, 100000);
            d->setDecimals(2);
            d->setPrefix(QStringLiteral("€ "));
            return d;
        }
        case OptionDraftModel::Distance: {
            auto *d = new QDoubleSpinBox(parent);
            d->setRange(0, 500);
            d->setDecimals(1);
            d->setSuffix(QStringLiteral(" km"));
            return d;
        }
        case OptionDraftModel::Rooms: {
            auto *s = new QSpinBox(parent);
            s->setRange(0, 10000);
            return s;
        }
        case OptionDraftModel::ValidUntil: {
            auto *d = new QDateEdit(parent);
            d->setCalendarPopup(true);
            d->setDisplayFormat(QStringLiteral("d MMM yyyy"));
            return d;
        }
        default:
            return QStyledItemDelegate::createEditor(parent, opt, index);
        }
    }
    void setEditorData(QWidget *editor, const QModelIndex &index) const override
    {
        if (auto *c = qobject_cast<QComboBox *>(editor)) {
            c->setCurrentText(index.data(Qt::EditRole).toString());
            return;
        }
        if (auto *d = qobject_cast<QDateEdit *>(editor)) {
            const QDate v = index.data(Qt::EditRole).toDate();
            d->setDate(v.isValid() ? v : QDate::currentDate().addDays(7));
            return;
        }
        QStyledItemDelegate::setEditorData(editor, index);
    }
    void setModelData(QWidget *editor, QAbstractItemModel *model, const QModelIndex &index) const override
    {
        if (auto *c = qobject_cast<QComboBox *>(editor)) {
            model->setData(index, c->currentText(), Qt::EditRole);
            return;
        }
        if (auto *d = qobject_cast<QDateEdit *>(editor)) {
            model->setData(index, d->date(), Qt::EditRole);
            return;
        }
        QStyledItemDelegate::setModelData(editor, model, index);
    }
};
}

AddOptionsPage::AddOptionsPage(AppContext &ctx, QWidget *parent)
    : PageView(QStringLiteral("Add hotel options from GTBeds"),
               QStringLiteral("Search GTBeds B2B, then type or import what you find. Net rates are what GTBeds charges us."), parent),
      m_ctx(ctx)
{
    auto *top = Ui::card();
    auto *tl = new QVBoxLayout(top);
    tl->setContentsMargins(22, 18, 22, 18);
    tl->setSpacing(10);
    m_event = new QComboBox;
    m_event->setMinimumWidth(420);
    tl->addWidget(Ui::field(QStringLiteral("Event"), m_event));
    m_summary = Ui::label(QString(), QStringLiteral("muted"));
    tl->addWidget(m_summary);
    body()->addWidget(top);

    // Upload / import
    auto *upload = Ui::card();
    auto *ul = new QHBoxLayout(upload);
    ul->setContentsMargins(22, 16, 22, 16);
    ul->setSpacing(12);
    auto *uploadText = new QVBoxLayout;
    uploadText->addWidget(Ui::label(QStringLiteral("GTBeds export files"), QStringLiteral("sectionTitle")));
    uploadText->addWidget(Ui::label(QStringLiteral("Import a CSV export to fill the table, or attach the PDF, Excel file or "
                                                   "screenshot so the team can see exactly what GTBeds showed."),
                                    QStringLiteral("muted")));
    m_files = new QListWidget;
    m_files->setMaximumHeight(90);
    uploadText->addWidget(m_files);
    ul->addLayout(uploadText, 1);
    auto *uploadButtons = new QVBoxLayout;
    auto *importBtn = Ui::button(QStringLiteral("Import GTBeds CSV..."));
    auto *attachBtn = Ui::button(QStringLiteral("Attach file..."));
    auto *copyBtn = Ui::button(QStringLiteral("Save a copy..."), QStringLiteral("link"));
    uploadButtons->addWidget(importBtn);
    uploadButtons->addWidget(attachBtn);
    uploadButtons->addWidget(copyBtn);
    uploadButtons->addStretch(1);
    ul->addLayout(uploadButtons);
    body()->addWidget(upload);

    // Editable table
    body()->addWidget(Ui::label(QStringLiteral("Hotel options"), QStringLiteral("sectionTitle")));
    body()->addWidget(Ui::label(QStringLiteral("Double-click a cell to edit. Submitted options are locked."), QStringLiteral("brassNote")));
    m_model = new OptionDraftModel(this);
    m_table = Ui::table(m_model);
    m_table->setItemDelegate(new OptionDelegate(m_table));
    m_table->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed | QAbstractItemView::AnyKeyPressed);
    m_table->setMinimumHeight(320);
    body()->addWidget(m_table);

    m_message = Ui::label(QString());
    m_message->setVisible(false);
    body()->addWidget(m_message);

    auto *actions = new QHBoxLayout;
    auto *addRow = Ui::button(QStringLiteral("Add hotel option"));
    auto *remove = Ui::button(QStringLiteral("Remove selected"));
    auto *saveBtn = Ui::button(QStringLiteral("Save changes"));
    auto *submitBtn = Ui::button(QStringLiteral("Submit options to Sales"), QStringLiteral("primary"));
    actions->addWidget(addRow);
    actions->addWidget(remove);
    actions->addStretch(1);
    actions->addWidget(saveBtn);
    actions->addWidget(submitBtn);
    body()->addLayout(actions);

    connect(m_event, &QComboBox::currentIndexChanged, this, [this] {
        if (!m_loading)
            Ui::guarded(this, [this] { loadEvent(); });
    });
    connect(addRow, &QPushButton::clicked, this, [this] {
        if (currentEventId() == 0)
            return;
        m_model->addBlankRow(currentEventId());
        const QModelIndex idx = m_model->index(m_model->rowCount() - 1, OptionDraftModel::Hotel);
        m_table->setCurrentIndex(idx);
        m_table->edit(idx);
    });
    connect(remove, &QPushButton::clicked, this, [this] {
        const auto sel = m_table->selectionModel()->selectedRows();
        if (sel.isEmpty()) {
            Ui::setMessage(m_message, QStringLiteral("Select a row first."), false);
            return;
        }
        const int row = sel.first().row();
        if (m_model->options().at(row).submitted) {
            Ui::setMessage(m_message, QStringLiteral("Submitted options cannot be removed."), false);
            return;
        }
        m_model->removeRowAt(row);
        Ui::setMessage(m_message, QStringLiteral("Removed. Click Save changes to keep this."), true);
    });
    connect(saveBtn, &QPushButton::clicked, this, [this] { save(); });
    connect(submitBtn, &QPushButton::clicked, this, &AddOptionsPage::submit);
    connect(importBtn, &QPushButton::clicked, this, &AddOptionsPage::importCsv);
    connect(attachBtn, &QPushButton::clicked, this, &AddOptionsPage::attachFile);
    connect(copyBtn, &QPushButton::clicked, this, &AddOptionsPage::saveFileCopy);
    connect(m_model, &OptionDraftModel::edited, this, [this] { m_message->setVisible(false); });
}

int AddOptionsPage::currentEventId() const { return m_event->currentData().toInt(); }

void AddOptionsPage::refresh()
{
    const int keep = currentEventId();
    m_loading = true;
    m_event->clear();
    for (const auto &e : m_ctx.options->eventsNeedingOptions())
        m_event->addItem(QStringLiteral("%1  (%2, %3)").arg(e.name, e.clientName, EventStatus::label(e.status)), e.id);
    m_loading = false;
    const int idx = m_event->findData(keep);
    m_event->setCurrentIndex(idx >= 0 ? idx : 0);
    loadEvent();
}

void AddOptionsPage::focusEvent(int eventId)
{
    const int idx = m_event->findData(eventId);
    if (idx >= 0)
        m_event->setCurrentIndex(idx);
}

void AddOptionsPage::loadEvent()
{
    const int id = currentEventId();
    m_message->setVisible(false);
    if (id == 0) {
        m_summary->setText(QStringLiteral("No open events. The Manager sends new events from the Send event page."));
        m_model->setOptions({});
        m_files->clear();
        return;
    }
    const Event e = m_ctx.events->event(id);
    m_summary->setText(QStringLiteral("%1. %2. Within %3 km. Options due %4.%5")
                           .arg(e.clientName, e.summaryLine())
                           .arg(e.maxDistanceKm, 0, 'f', 1)
                           .arg(Theme::date(e.optionsDue), e.notes.isEmpty() ? QString() : QStringLiteral(" Note: ") + e.notes));
    m_model->setOptions(m_ctx.options->options(id));
    m_table->resizeColumnsToContents();
    m_fileList = m_ctx.options->files(id);
    m_files->clear();
    for (const auto &f : m_fileList)
        m_files->addItem(QStringLiteral("%1   (%2 KB, %3)").arg(f.fileName).arg(qMax(1, f.sizeBytes / 1024)).arg(Theme::date(f.uploadedAt.date())));
    if (m_fileList.isEmpty())
        m_files->addItem(QStringLiteral("No files attached yet."));
}

bool AddOptionsPage::save()
{
    const int eventId = currentEventId();
    if (eventId == 0)
        return false;
    // Validate first so nothing is half-saved
    for (int row : m_model->dirtyRows()) {
        const QStringList p = m_model->options().at(row).validate();
        if (!p.isEmpty()) {
            Ui::setMessage(m_message, QStringLiteral("Row %1: %2").arg(row + 1).arg(p.join(QLatin1Char(' '))), false);
            m_table->selectRow(row);
            return false;
        }
    }
    int saved = 0;
    const bool ok = Ui::guarded(this, [&] {
        for (int id : m_model->removedIds()) {
            m_ctx.options->removeOption(id);
            ++saved;
        }
        for (int row : m_model->dirtyRows()) {
            HotelOption o = m_model->options().at(row);
            o.eventId = eventId;
            if (o.id > 0)
                m_ctx.options->updateOption(o);
            else
                m_ctx.options->addOption(o);
            ++saved;
        }
    });
    Ui::guarded(this, [this] { loadEvent(); });
    if (ok)
        Ui::setMessage(m_message, saved ? QStringLiteral("Saved %1 change(s).").arg(saved) : QStringLiteral("Nothing to save."), true);
    return ok;
}

void AddOptionsPage::submit()
{
    if (currentEventId() == 0)
        return;
    if (!m_model->dirtyRows().isEmpty() || !m_model->removedIds().isEmpty()) {
        if (!save())
            return;
    }
    int drafts = 0;
    for (const auto &o : m_model->options())
        if (!o.submitted)
            ++drafts;
    if (drafts == 0) {
        Ui::setMessage(m_message, QStringLiteral("There are no new draft options to submit."), false);
        return;
    }
    if (!Ui::confirm(this, QStringLiteral("Submit to Sales"),
                     QStringLiteral("Submit %1 option(s) to Sales? Sales will see the hotels and net rates, and the options "
                                    "will be locked.").arg(drafts),
                     QStringLiteral("Submit to Sales")))
        return;
    int n = 0;
    if (Ui::guarded(this, [&] { n = m_ctx.options->submitToSales(currentEventId()); })) {
        Ui::guarded(this, [this] { loadEvent(); });
        Ui::setMessage(m_message, QStringLiteral("Sent to Sales. It now shows on the Sales dashboard with %1 new option(s).").arg(n), true);
        emit dataChanged();
    }
}

void AddOptionsPage::importCsv()
{
    if (currentEventId() == 0)
        return;
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Import GTBeds CSV"), QString(),
                                                      QStringLiteral("CSV files (*.csv *.txt);;All files (*)"));
    if (path.isEmpty())
        return;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        Ui::showError(this, QStringLiteral("Could not open %1.").arg(path));
        return;
    }
    const auto result = GtbedsImport::parseCsv(QString::fromUtf8(f.readAll()), currentEventId());
    m_model->appendOptions(result.options);
    m_table->resizeColumnsToContents();
    QString text = QStringLiteral("Imported %1 row(s). Check them, then click Save changes.").arg(result.options.size());
    if (!result.warnings.isEmpty())
        text += QStringLiteral("\n") + result.warnings.join(QLatin1Char('\n'));
    Ui::setMessage(m_message, text, result.warnings.isEmpty());
}

void AddOptionsPage::attachFile()
{
    if (currentEventId() == 0)
        return;
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Attach GTBeds file"), QString(),
        QStringLiteral("GTBeds exports (*.pdf *.xlsx *.xls *.csv *.png *.jpg *.jpeg);;All files (*)"));
    if (path.isEmpty())
        return;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        Ui::showError(this, QStringLiteral("Could not open %1.").arg(path));
        return;
    }
    const QByteArray data = f.readAll();
    if (Ui::guarded(this, [&] { m_ctx.options->attachFile(currentEventId(), QFileInfo(path).fileName(), data); })) {
        Ui::guarded(this, [this] { loadEvent(); });
        Ui::setMessage(m_message, QStringLiteral("Attached %1.").arg(QFileInfo(path).fileName()), true);
    }
}

void AddOptionsPage::saveFileCopy()
{
    const int row = m_files->currentRow();
    if (row < 0 || row >= m_fileList.size()) {
        Ui::setMessage(m_message, QStringLiteral("Select an attached file first."), false);
        return;
    }
    const AttachedFile af = m_fileList.at(row);
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Save a copy"), af.fileName);
    if (path.isEmpty())
        return;
    Ui::guarded(this, [&] {
        const QByteArray data = m_ctx.options->fileContent(af.id);
        QFile out(path);
        if (!out.open(QIODevice::WriteOnly) || out.write(data) != data.size())
            throw DomainError(QStringLiteral("Could not write %1.").arg(path));
        Ui::setMessage(m_message, QStringLiteral("Saved %1.").arg(path), true);
    });
}

#pragma once
#include "ui/MainWindow.h"
#include "ui/TableModels.h"
#include "ui/Widgets.h"

class QComboBox;
class QTableView;
class QListWidget;

// Operations: add hotel options found in GTBeds (manual rows or CSV import), attach export files, submit.
class AddOptionsPage : public PageView {
    Q_OBJECT
public:
    explicit AddOptionsPage(AppContext &ctx, QWidget *parent = nullptr);
    void refresh() override;
    void focusEvent(int eventId) override;
private:
    int currentEventId() const;
    void loadEvent();
    bool save();
    void submit();
    void importCsv();
    void attachFile();
    void saveFileCopy();
    AppContext &m_ctx;
    QComboBox *m_event;
    QLabel *m_summary;
    QLabel *m_message;
    OptionDraftModel *m_model;
    QTableView *m_table;
    QListWidget *m_files;
    QVector<AttachedFile> m_fileList;
    bool m_loading = false;
};

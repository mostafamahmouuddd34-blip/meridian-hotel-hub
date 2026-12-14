#pragma once
#include "ui/MainWindow.h"
#include "ui/Widgets.h"

class NoAccessPage : public PageView {
    Q_OBJECT
public:
    explicit NoAccessPage(AppContext &ctx, QWidget *parent = nullptr);
};

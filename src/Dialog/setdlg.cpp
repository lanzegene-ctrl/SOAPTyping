#include "setdlg.h"
#include "ui_setdlg.h"
#include "Core/core.h"

SetDlg::SetDlg(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::SetDlg)
{
    ui->setupUi(this);
    ConnectSignalandSlot();
    QString strig;
    Core::GetInstance()->GetConfig("Set/Ignore", strig);
    if(strig == "1")
    {
        ui->checkBox->setCheckState(Qt::Checked);
    }
    else
    {
        ui->checkBox->setCheckState(Qt::Unchecked);
    }

    QString strQual;
    Core::GetInstance()->GetConfig("Set/QualThreshold", strQual);
    if(!strQual.isEmpty())
    {
        ui->spinBoxQualThreshold->setValue(strQual.toInt());
    }

    QString strFThreshold;
    Core::GetInstance()->GetConfig("Set/FThreshold", strFThreshold);
    if(!strFThreshold.isEmpty())
    {
        ui->doubleSpinBoxFThreshold->setValue(strFThreshold.toDouble());
    }
}

SetDlg::~SetDlg()
{
    delete ui;
}

void SetDlg::ConnectSignalandSlot()
{
    connect(ui->btnReset, &QPushButton::clicked, this, &SetDlg::slotClickResetButton);
    connect(ui->btnSave, &QPushButton::clicked, this, &SetDlg::slotClickSaveButton);
    connect(ui->btnExit, &QPushButton::clicked, this, &SetDlg::close);
}

void SetDlg::slotClickResetButton()
{
    ui->checkBox->setCheckState(Qt::Checked);
    Core::GetInstance()->SetConfig("Set/Ignore", "1");
    ui->spinBoxQualThreshold->setValue(20);
    Core::GetInstance()->SetConfig("Set/QualThreshold", "20");
    ui->doubleSpinBoxFThreshold->setValue(0.30);
    Core::GetInstance()->SetConfig("Set/FThreshold", "0.3");
}

void SetDlg::slotClickSaveButton()
{
    if(ui->checkBox->isChecked())
    {
        Core::GetInstance()->SetConfig("Set/Ignore", "1");
    }
    else
    {
        Core::GetInstance()->SetConfig("Set/Ignore", "0");
    }

    Core::GetInstance()->SetConfig("Set/QualThreshold",
                                   QString::number(ui->spinBoxQualThreshold->value()));
    Core::GetInstance()->SetConfig("Set/FThreshold",
                                   QString::number(ui->doubleSpinBoxFThreshold->value()));
    close();
}

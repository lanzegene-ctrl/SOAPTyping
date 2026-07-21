#include "savefiledlg.h"
#include "ui_savefiledlg.h"
#include "DataBase/soaptypingdb.h"
#include <QMessageBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QDir>
#include <QDate>
#include <QTextStream>
#include "Core/core.h"


SaveFileDlg::SaveFileDlg(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::SaveFileDlg)
{
    ui->setupUi(this);
    InitUI();
    setTableDefaultData();
    ConnectSignalandSlot();
}

SaveFileDlg::~SaveFileDlg()
{
    delete ui;
}

void SaveFileDlg::InitUI()
{
    ui->tableWidget->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tableWidget->setAlternatingRowColors(true);
    ui->tableWidget->horizontalHeader()->setStretchLastSection(true);
    ui->tableWidget->verticalHeader()->setVisible(false);
    ui->tableWidget->setColumnCount(4);
    ui->tableWidget->setColumnWidth(0, 200);
    ui->tableWidget->setColumnWidth(1, 150);
    ui->tableWidget->setColumnWidth(2, 150);
    ui->tableWidget->setColumnWidth(3, 70);

    QStringList header;
    header<<"Sample Name"<<"Analysis Type"<<"Mark Type"<<"User";
    ui->tableWidget->setHorizontalHeaderLabels(header);

    //让用户看得见存档到底存去哪(首次运行取默认值)。只读，改动一律走 Browse，
    //避免手输出不存在的路径。
    ui->lineEditDir->setText(QDir::toNativeSeparators(Core::GetInstance()->GetResultDir()));
}

void SaveFileDlg::ConnectSignalandSlot()
{
    connect(ui->checkall, &QCheckBox::clicked, this, &SaveFileDlg::slotClickCheckAllBox);
    connect(ui->savebydate, &QCheckBox::clicked,this, &SaveFileDlg::slotClickCheckSaveByDateBox);
    connect(ui->btnsave, &QPushButton::clicked, this, &SaveFileDlg::slotClickSaveButton);
    connect(ui->btnexit, &QPushButton::clicked, this, &SaveFileDlg::close);
    connect(ui->btnBrowseDir, &QPushButton::clicked, this, &SaveFileDlg::slotClickBrowseDir);
}

void SaveFileDlg::slotClickBrowseDir()
{
    const QString dir = QFileDialog::getExistingDirectory(
                this, tr("Choose a folder to save results"), Core::GetInstance()->GetResultDir());
    if(dir.isEmpty())
        return; //用户取消，保持原样
    Core::GetInstance()->SetResultDir(dir);
    ui->lineEditDir->setText(QDir::toNativeSeparators(dir));
}

void SaveFileDlg::slotClickCheckAllBox(bool ischeck)
{
    for(int i=0; i<ui->tableWidget->rowCount(); i++)
    {
        Qt::CheckState state = ischeck ? Qt::Checked : Qt::Unchecked;
        ui->tableWidget->item(i, 0)->setCheckState(state);
    }
}

void SaveFileDlg::slotClickCheckSaveByDateBox(bool ischeck)
{
    m_bSaveByDate = ischeck;
}

void SaveFileDlg::slotClickSaveButton()
{
    int i_row = ui->tableWidget->rowCount();
    if(i_row > 0)
    {
        QVector<SampleTreeInfo_t> vec_checked;
        for(int i=0; i<i_row;i++)
        {
            if(ui->tableWidget->item(i, 0)->checkState() == Qt::Checked)
            {
                QString str_name = ui->tableWidget->item(i, 0)->text();
                vec_checked.push_back(m_map_SampleTreeInfo[str_name]);
            }
        }

        if(vec_checked.empty())
        {
            QMessageBox::warning(this, tr("Soap Typing"), "Please choose sample to save!");
            return;
        }

        ui->checkall->setEnabled(false);
        ui->savebydate->setEnabled(false);
        ui->btnexit->setEnabled(false);
        ui->btnsave->setEnabled(false);
        saveFileT(vec_checked);
        close();
    }
}

void SaveFileDlg::saveFileT(QVector<SampleTreeInfo_t> &sampleInfos)
{
    ui->status->setText("Waiting:..");
    ui->progressBar->setRange(0, sampleInfos.size());

    for(int i=0; i<sampleInfos.size(); i++)
    {
        saveSampleT(m_bSaveByDate,sampleInfos.at(i));
        ui->progressBar->setValue(i+1);
    }

    ui->status->setText("Ready:");
    return;
}

void SaveFileDlg::setTableDefaultData()
{
    SoapTypingDB::GetInstance()->getSampleTreeDataFromSampleTable(m_map_SampleTreeInfo);

    ui->tableWidget->setRowCount(m_map_SampleTreeInfo.size()); //必须设置，且要放置到前面，否则不显示表格内容
    int i = 0;
    foreach(const SampleTreeInfo_t& info, m_map_SampleTreeInfo.values())
    {
        QTableWidgetItem *item = new QTableWidgetItem;

        ui->tableWidget->setRowHeight(i, 20);
        item->setCheckState(Qt::Checked);
        item->setIcon(Core::GetInstance()->getIcon(info.analysisType, info.markType));
        item->setText(info.sampleName);
        ui->tableWidget->setItem(i, 0, item);

        item = new QTableWidgetItem;
        item->setText(Core::GetInstance()->getAnalysisType(info.analysisType));
        ui->tableWidget->setItem(i, 1, item);

        item = new QTableWidgetItem;
        item->setText(Core::GetInstance()->getMarkType(info.markType));
        ui->tableWidget->setItem(i, 2, item);

        item = new QTableWidgetItem;
        item->setText("default");
        ui->tableWidget->setItem(i, 3, item);
        i++;
    }

}

void SaveFileDlg::saveSampleT(bool isBydate, const SampleTreeInfo_t &sampleInfo)
{
    QString dirPath;
    QString str_date("");
    if (isBydate)
    {
        str_date = QDate::currentDate().toString("yyyyMMdd");
        dirPath = QString("%1%2%3_%4").arg(Core::GetInstance()->GetResultDir()).arg(QDir::separator()).arg(sampleInfo.sampleName).arg(str_date);
    }
    else
    {
        dirPath = QString("%1%2%3").arg(Core::GetInstance()->GetResultDir()).arg(QDir::separator()).arg(sampleInfo.sampleName);
    }

    QDir dir0;
    dir0.mkpath(dirPath);

    QString listFileName = QString("%1%2list.txt").arg(dirPath).arg(QDir::separator());
    QFile file(listFileName);
    if(file.exists())
    {
        file.remove();
    }
    if(!file.open(QFile::WriteOnly))
        return; //写不进去就别往下走：原先忽略返回值，会静默丢失保存内容
    QTextStream stream(&file);
    QString outFile = QString("%1%2%3.txt").arg(dirPath).arg(QDir::separator()).arg(sampleInfo.sampleName);
    stream<<"AType:"<<sampleInfo.analysisType<<"\n";
    stream<<"MType:"<<sampleInfo.markType<<"\n";
    //list.txt 里只记文件名，不记路径：所有文件本就与 list.txt 同目录，
    //载入时相对 list.txt 自身位置解析即可。这样整个存档目录可以随意搬动、
    //拷贝给同事，路径都不会失效——存路径(无论相对还是绝对)都做不到这点。
    //附带好处：文件名不含冒号，Windows 的 C:\ 也不会把 split(':') 切坏。
    stream<<"sampleTable:"<<QFileInfo(outFile).fileName()<<"\n";
    SoapTypingDB::GetInstance()->saveSample(sampleInfo.sampleName, outFile, str_date);

    for(int i=0; i<sampleInfo.treeinfo.size(); i++)
    {
        const FileTreeInfo_t &fileInfo = sampleInfo.treeinfo.at(i);
        outFile = QString("%1%2%3.txt").arg(dirPath).arg(QDir::separator()).arg(fileInfo.fileName);
        if (fileInfo.isGssp)
        {
            stream<<"gsspFileTable:"<<QFileInfo(outFile).fileName()<<"\n";
            SoapTypingDB::GetInstance()->saveFile(fileInfo.isGssp, fileInfo.fileName, outFile, dirPath, str_date);
        }
        else
        {
            stream<<"fileTable:"<<QFileInfo(outFile).fileName()<<"\n";
            SoapTypingDB::GetInstance()->saveFile(fileInfo.isGssp, fileInfo.fileName, outFile, dirPath, str_date);
        }

    }
    file.close();
}


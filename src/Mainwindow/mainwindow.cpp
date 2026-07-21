#include "mainwindow.h"
#include "ui_mainwindow.h"
//#include <QtCharts/QChartView>
//#include <QtCharts/QSplineSeries>
#include "Dialog/openfiledialog.h"
#include <QSplitter>
#include "sampletreewidget.h"
#include "matchlistwidget.h"
#include <QScrollArea>
#include "multipeakwidget.h"
#include "exonnavigatorwidget.h"
#include "basealigntablewidget.h"
#include <QtDebug>
#include <QScrollBar>
#include <QTime>
#include "Dialog/savefiledlg.h"
#include "Dialog/loadfiledlg.h"
#include "Dialog/deletefiledlg.h"
#include "Dialog/reportdlg.h"
#include "DataBase/soaptypingdb.h"
#include <QMessageBox>
#include "ThreadTask/analysissamplethreadtask.h"
#include "Dialog/allelepairdlg.h"
#include "Dialog/setdlg.h"
#include "Dialog/exontimdlg.h"
#include "Dialog/alignmentdlg.h"
#include "Dialog/updatedatadlg.h"
#include <QFileInfo>
#include <QDesktopServices>
#include "log/log.h"
#include <QCloseEvent>
#include <QThreadPool>
#include <QPushButton>
#include "Core/core.h"

//QT_CHARTS_USE_NAMESPACE

const QString VERSION("26.07.21");

MainWindow::MainWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWindow)
{
    m_bChangeDB = false;
    ui->setupUi(this);
    InitUI();
    ConnectSignalandSlot();
    SetStatusbar();
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::InitUI()
{
    QSplitter *leftSplitter = new QSplitter(Qt::Vertical);
    QSplitter *rightSplitter = new QSplitter(Qt::Vertical);
    QSplitter *mainSplitter = new QSplitter(Qt::Horizontal);

    m_pExonNavigatorWidget = new ExonNavigatorWidget;
    //m_pExonNavigatorWidget->setMinimumHeight(100);
    //m_pExonNavigatorWidget->setMaximumHeight(100);

    m_pBaseAlignTableWidget = new BaseAlignTableWidget;
    m_pBaseAlignTableWidget->setMinimumHeight(250); // 微调高度预留，减少约 1 行空间

    m_pPeak_area = new QScrollArea;
    m_pMultiPeakWidget = new MultiPeakWidget();
    m_pPeak_area->setWidget(m_pMultiPeakWidget);
    m_pMultiPeakWidget->setMinimumHeight(400);

    m_pSampleTreeWidget = new SampleTreeWidget;
    m_pSampleTreeWidget->setMinimumSize(400,320);

    m_pMatchListWidget = new MatchListWidget;

    leftSplitter->addWidget(m_pExonNavigatorWidget);
    leftSplitter->addWidget(m_pBaseAlignTableWidget);
    leftSplitter->addWidget(m_pPeak_area);
    leftSplitter->setStretchFactor(0,10);
    leftSplitter->setStretchFactor(1,50);
    leftSplitter->setStretchFactor(2,40);

    rightSplitter->addWidget(m_pSampleTreeWidget);
    rightSplitter->addWidget(m_pMatchListWidget);
    rightSplitter->setStretchFactor(0,50);
    rightSplitter->setStretchFactor(1,50);

    mainSplitter->addWidget(leftSplitter);
    mainSplitter->addWidget(rightSplitter);
    mainSplitter->setStretchFactor(0,75);
    mainSplitter->setStretchFactor(1,25);

    ui->verticalLayout->addWidget(mainSplitter);
    ui->actionAnalyze->setEnabled(false);
    ui->statusbarleft->setStyleSheet("QLabel{border:1px solid rgb(139,139,139);}");
    ui->statusbarright->setStyleSheet("QLabel{border:1px solid rgb(139,139,139);}");

    ui->actionApply_All->setIconVisibleInMenu(true);
    ui->actionApply_One->setIconVisibleInMenu(false);
    ui->actionEdit_Multi->setIconVisibleInMenu(false);
    ui->actionEdit_One->setIconVisibleInMenu(true);
}

void MainWindow::ConnectSignalandSlot()
{
    connect(ui->actionOpen, &QAction::triggered, this, &MainWindow::slotShowOpenDlg);
    connect(ui->actionLoad, &QAction::triggered, this, &MainWindow::slotShowLoadFileDlg);
    connect(ui->actionSave, &QAction::triggered, this, &MainWindow::slotShowSaveDlg);
    connect(ui->actionDelete, &QAction::triggered, this, &MainWindow::slotShowDeleteDlg);
    connect(ui->actionExport, &QAction::triggered, this, &MainWindow::slotShowExportDlg);

    connect(ui->actionReset, &QAction::triggered, this, &MainWindow::slotReset);
    connect(ui->actionForward, &QAction::triggered, this, &MainWindow::slotMisPosForward);
    connect(ui->actionBackward, &QAction::triggered, this, &MainWindow::slotMisPosBackward);
    connect(ui->actionApproval, &QAction::triggered, this, &MainWindow::slotMarkAllSampleApproved);
    connect(ui->actionReview, &QAction::triggered, this, &MainWindow::slotMarkAllSampleReviewed);
    connect(ui->actionAllele_Comparator, &QAction::triggered, this, &MainWindow::slotAlignPair);
    connect(ui->actionAllele_Alignment, &QAction::triggered, this, &MainWindow::slotAlignLab);
    connect(ui->actionUpdate_Database, &QAction::triggered, this, &MainWindow::slotUpdateDatabase);
    connect(ui->actionSet_Thread, &QAction::triggered, this, &MainWindow::slotControl);
    connect(ui->actionSet_Exon_Trim, &QAction::triggered, this, &MainWindow::slotSetExonTrim);

    connect(ui->actionY_Range_Zoom_Increase, &QAction::triggered, this, &MainWindow::slotyRangeRoomUp);
    connect(ui->actionY_Range_Zoom_Reduce, &QAction::triggered, this, &MainWindow::slotyRangeRoomDown);
    connect(ui->actionY_Zoom_Increase, &QAction::triggered, this, &MainWindow::slotyRoomUp);
    connect(ui->actionY_Zoom_Reduce, &QAction::triggered, this, &MainWindow::slotyRoomDown);
    connect(ui->actionX_Zoom_Increase, &QAction::triggered, this, &MainWindow::slotxRoomUp);
    connect(ui->actionX_Zoom_Reduce, &QAction::triggered, this, &MainWindow::slotxRoomDown);
    connect(ui->actionReset_Zoom_Setting, &QAction::triggered, this, &MainWindow::slotResetRoom);


    connect(ui->actionApply_All, &QAction::triggered, this, &MainWindow::slotApplyAll);
    connect(ui->actionApply_All, &QAction::triggered, m_pMultiPeakWidget, &MultiPeakWidget::slotApplyAll);
    connect(ui->actionApply_One, &QAction::triggered, this, &MainWindow::slotApplyOne);
    connect(ui->actionApply_One, &QAction::triggered, m_pMultiPeakWidget, &MultiPeakWidget::slotApplyOne);
    connect(ui->actionEdit_Multi, &QAction::triggered, this, &MainWindow::slotAnalyseLater);
    connect(ui->actionEdit_Multi, &QAction::triggered, m_pMultiPeakWidget, &MultiPeakWidget::slotAnalyseLater);
    connect(ui->actionEdit_One, &QAction::triggered, this, &MainWindow::slotAnalyseNow);
    connect(ui->actionEdit_One, &QAction::triggered, m_pMultiPeakWidget, &MultiPeakWidget::slotAnalyseNow);
    connect(ui->actionAnalyze, &QAction::triggered, this, &MainWindow::slotanalyse);
    connect(m_pMultiPeakWidget, &MultiPeakWidget::signalPeakAct, this, &MainWindow::slotPeakAct);

    connect(ui->actionAbout, &QAction::triggered, this, &MainWindow::slotAbout);
    connect(ui->actionHelp_Documents, &QAction::triggered, this, &MainWindow::slotHelp);


    connect(m_pSampleTreeWidget, &QTreeWidget::itemClicked, this, &MainWindow::slotSampleTreeItemChanged);

    connect(m_pExonNavigatorWidget, &ExonNavigatorWidget::signalExonFocusPosition,
            this, &MainWindow::slotExonFocusPosition);

    connect(m_pBaseAlignTableWidget, &QTableWidget::itemClicked, this, &MainWindow::slotAlignTableFocusPosition);

    connect(m_pMultiPeakWidget, &MultiPeakWidget::signalPeakFocusPosition, this, &MainWindow::slotPeakFocusPosition);

    connect(m_pMultiPeakWidget, &MultiPeakWidget::SignalChangePeak, this, &MainWindow::slotChangePeak);

    connect(m_pMatchListWidget, &MatchListWidget::signalAllelePair, this, &MainWindow::slotAllelePairChanged);

    connect(m_pBaseAlignTableWidget, &BaseAlignTableWidget::signalTypeMisMatchPosition,
            this, &MainWindow::slotTypeMisMatchPostion);

    connect(m_pMultiPeakWidget, &MultiPeakWidget::signalSendStatusBarMsg, this , &MainWindow::slotShowStatusBarMsg);

    connect(m_pMultiPeakWidget, &MultiPeakWidget::signalChangeDB, this, &MainWindow::slotChangeDB);
    connect(m_pMultiPeakWidget, &MultiPeakWidget::signalChangeDBByFile, this, &MainWindow::slotChangeDBByFile);

    connect(m_pSampleTreeWidget, &SampleTreeWidget::signalChangeDBByFile, this, &MainWindow::slotChangeDBByFile);

    connect(m_pMatchListWidget, &MatchListWidget::signalChangeDB, this, &MainWindow::slotChangeDB);

    connect(m_pSampleTreeWidget, &SampleTreeWidget::signalClearAll, this, &MainWindow::slotClearAll);
}

void MainWindow::DisConnectSignalandSolt()
{

}

void MainWindow::InitData()
{
    SoapTypingDB::GetInstance()->getGeneVersion(m_str_GeneVer);
    //标题栏常显软件版本与数据库(IMGT/HLA)版本
    {
        QString dbVer = m_str_GeneVer.trimmed().isEmpty() ? QString("N/A") : m_str_GeneVer.trimmed();
        setWindowTitle(QString("SoapTyping  V%1    Database: %2").arg(VERSION).arg(dbVer));
    }
#ifndef QT_NO_DEBUG
    if(!m_str_GeneVer.isEmpty()) //如果m_str_GeneVer不为空,则认为getetable不为空
    {
        m_pSampleTreeWidget->SetTreeData();
    }
#else
    SoapTypingDB::GetInstance()->deleteTable("fileTable");
    SoapTypingDB::GetInstance()->deleteTable("gsspFileTable");
    SoapTypingDB::GetInstance()->deleteTable("sampleTable");
#endif
}

void MainWindow::slotShowOpenDlg()
{
    OpenFileDialog dlg(this);
    dlg.exec();

    m_pMatchListWidget->SetRefresh(true);
    m_pExonNavigatorWidget->SetRefresh(true);
    m_pBaseAlignTableWidget->SetRefresh(true);
    m_pMultiPeakWidget->SetRefresh(true);
    m_pSampleTreeWidget->SetTreeData();
}

void MainWindow::SetStatusbar()
{
    QString strA("<b><font color='#39B54A' size='5'>A</font></b>");
    QString strC("<b><font color='#0000ff' size='5'>C</font></b>");
    QString strG("<b><font color='#000000' size='5'>G</font></b>");
    QString strT("<b><font color='#ff0000' size='5'>T</font></b>");

    QString strR("<b><font color='#C1272d' size='5'>R-</font></b>");
    QString strY("<b><font color='#C1272d' size='5'>Y-</font></b>");
    QString strK("<b><font color='#C1272d' size='5'>K-</font></b>");
    QString strM("<b><font color='#C1272d' size='5'>M-</font></b>");
    QString strS("<b><font color='#C1272d' size='5'>S-</font></b>");
    QString strW("<b><font color='#C1272d' size='5'>W-</font></b>");
    QString strB("<b><font color='#C1272d' size='5'>B-</font></b>");
    QString strD("<b><font color='#C1272d' size='5'>D-</font></b>");
    QString strH("<b><font color='#C1272d' size='5'>H-</font></b>");
    QString strV("<b><font color='#C1272d' size='5'>V-</font></b>");
    // 用不折叠空格分隔各组：普通空格在富文本(HTML)渲染时多个会被合并成一个，导致各组挤在一起
    QString strspace("&nbsp;&nbsp;&nbsp;&nbsp;");

    QString str = strR + strA+ strG + strspace +
                  strY + strT + strC + strspace +
                  strK + strG + strT + strspace +
                  strM + strA + strC + strspace +
                  strS + strG + strC + strspace +
                  strW + strA + strT + strspace +
                  strB + strG + strT + strC + strspace +
                  strD + strG + strA + strT + strspace +
                  strH + strA + strC + strT + strspace +
                  strV + strG + strC + strA;

    //在碱基图例后并排显示数据库(IMGT/HLA)版本
    QString dbVer;
    SoapTypingDB::GetInstance()->getGeneVersion(dbVer);
    if(dbVer.trimmed().isEmpty())
        dbVer = "N/A";
    str += strspace + strspace
         + QString("<b><font color='#888888' size='4'>DB: %1</font></b>").arg(dbVer.trimmed());

    ui->statusbarleft->setText(str);
}

void MainWindow::slotSampleTreeItemChanged(QTreeWidgetItem *item, int col)
{
    if(item == nullptr)
    {
        return;
    }

    QString str_sample;
    QString str_gene;
    QString strfile;
    QString str_info;

    QTreeWidgetItem *pParent = item->parent();
    if(pParent == nullptr)
    {
        str_sample = item->text(0);
        str_gene = item->text(1);
        strfile = "Combined";
        str_info = "";
    }
    else
    {
        str_sample = pParent->text(0);
        str_gene  = pParent->text(1);
        strfile = item->text(0);
        str_info = item->text(1);
    }

    LOG_DEBUG("%s",strfile.toStdString().c_str());

    if(strfile.contains("Combined"))
    {
        m_pMatchListWidget->SetTableData(str_sample,strfile, str_info, col);
        return;
    }

    if(!strfile.contains(".ab1"))//如果不是ab1文件，左侧的模块不用刷新
    {
        return;
    }

    m_pSelectItem = item;
    m_str_SelectFile = strfile;
    m_str_SelectSample = str_sample;
    m_str_SelectGene = str_gene;   //树上已有基因名，后续直接用，避免从文件名推断

    m_pExonNavigatorWidget->SetExonData(str_sample, str_gene);

    m_pBaseAlignTableWidget->SetAlignTableData(str_sample,strfile, str_info, col);

    int index_exon = str_info.left(1).toInt();
    if(str_info.contains("Filter"))//如果是gssp文件
    {
        index_exon = item->data(0,Qt::UserRole).toInt();
    }
    m_pMultiPeakWidget->SetPeakData(str_sample,index_exon, m_str_SelectFile);

    int startpos=0;
    int selectpos=0;
    int exonstartpos=0;
    m_pExonNavigatorWidget->setSelectFramePosition(index_exon, startpos, selectpos, exonstartpos);
    LOG_DEBUG("%d %d %d %d",index_exon, startpos, selectpos, exonstartpos);

    int i_columnPos = selectpos - startpos;
    m_pBaseAlignTableWidget->selectColumn(i_columnPos);
    m_pBaseAlignTableWidget->scrollColumnToLeft(i_columnPos);

    m_pMultiPeakWidget->SetSelectPos(selectpos,270);

    m_pMatchListWidget->SetTableData(str_sample,strfile, str_info, col);
}

//导航条起始pos,选中的峰图pos，选中的导航条起始pos,选中的导航条index
void MainWindow::slotExonFocusPosition(int startpos, int selectpos, int exonstartpos, int index)
{
    if(m_bChangeDB)
    {
        m_bChangeDB = false;
        return;
    }
    LOG_DEBUG("%d %d %d %d",startpos, selectpos, exonstartpos, index);
    int i_columnPos = selectpos - startpos; //二者之差为表格的第几列
    //选中哪一列就滚哪一列：原来选中 i_columnPos+1、滚动却按 i_columnPos 算，两者错开一列
    m_pBaseAlignTableWidget->selectColumn(i_columnPos+1);
    m_pBaseAlignTableWidget->scrollColumnToLeft(i_columnPos+1);

    //int i_sub = selectpos - exonstartpos;
    m_pSampleTreeWidget->SetSelectItem(index, m_str_SelectSample);
    //m_pSampleTreeWidget->SetSelectItemByName(m_str_SelectSample, m_str_SelectFile);
    m_pMultiPeakWidget->SetPeakData(m_str_SelectSample, index, m_str_SelectFile);
    m_pMultiPeakWidget->SetSelectPos(selectpos,270);
}

void MainWindow::slotAlignTableFocusPosition(QTableWidgetItem *item)
{
    int selectpos;
    int exonstartpos;
    int index;


    int i_colnum = item->column();
    QTableWidgetItem *item_first = item->tableWidget()->item(0,i_colnum);
    if(i_colnum < 1 || item_first->text().isEmpty())
    {
        return;
    }

    //列坐标交给表格自己算：columnViewportPosition() 已计入列宽与当前横向滚动，
    //原来手写的 i_colnum*25+240 把列宽写死成 25、列0写死成 240，而实际是 20 / 230
    //(见 BaseAlignTableWidget 构造)，误差 30+5*列号，越往右偏得越多。
    int xx = m_pBaseAlignTableWidget->columnViewportPosition(i_colnum);

    m_pExonNavigatorWidget->SetSelectPos(i_colnum, selectpos, exonstartpos ,index);
    LOG_DEBUG("%d %d %d %d",i_colnum, selectpos, exonstartpos ,index);

    //m_pSampleTreeWidget->SetSelectItem(index, m_str_SelectSample);
    m_pSampleTreeWidget->SetSelectItemByName(m_str_SelectSample, m_str_SelectFile);
    m_pMultiPeakWidget->SetPeakData(m_str_SelectSample, index, m_str_SelectFile);
    m_pMultiPeakWidget->SetSelectPos(selectpos, xx);
}

void MainWindow::slotPeakFocusPosition(int index, int colnum, QPoint &pos)
{
    //LOG_DEBUG("%d %d",index, colnum);
    int i_columnPos;
    m_pExonNavigatorWidget->SetSelectFramePos(index, colnum,i_columnPos);
    const int targetCol = i_columnPos + 1;
    m_pBaseAlignTableWidget->selectColumn(targetCol);

    //把 targetCol 滚到峰图上被点击处的横坐标，使两侧视觉对齐。
    //原来手写 i_columnPos*25+240：列宽写死 25(实际 20)、列0写死 240(实际 230)，
    //且滚动目标用 i_columnPos 而选中的是 i_columnPos+1，两者不是同一列。
    m_pBaseAlignTableWidget->scrollColumnToViewportX(targetCol, pos.rx());
}

void MainWindow::slotChangePeak(QString &str_file)
{
    m_str_SelectFile = str_file;
    m_pSampleTreeWidget->SetSelectItemByName( m_str_SelectSample, str_file);
}

void MainWindow::slotShowSaveDlg()
{
    SaveFileDlg dlg(this);
    dlg.exec();
}


void MainWindow::slotShowLoadFileDlg()
{
    LoadFileDlg load(this);
    load.exec();

    //Load 会把存档写回 sampleTable/fileTable/gsspFileTable，但界面不会自己发现数据变了。
    //缺了这些，载入后界面毫无变化，表现为"点导入没反应"(数据其实已经进库)。
    //SetRefresh 同样不能少：若之前打开过同名样品，各面板会因"名字没变"而早退不重建。
    //与 slotShowOpenDlg 保持一致——凡改动工作数据的入口都该走这同一套刷新。
    m_pMatchListWidget->SetRefresh(true);
    m_pExonNavigatorWidget->SetRefresh(true);
    m_pBaseAlignTableWidget->SetRefresh(true);
    m_pMultiPeakWidget->SetRefresh(true);
    m_pSampleTreeWidget->SetTreeData();
}

void MainWindow::slotShowDeleteDlg()
{
    DeleteFileDlg dlg(this);
    dlg.exec();

    //删除会让各面板缓存的样品/文件名对应的数据失效，但名字本身没变——
    //而它们正是靠"名字变没变"决定要不要重建的(见各 SetXxxData 开头的早退判断)。
    //不强制刷新的话，删除后再载入同名样品会被判定为"没变化"而直接早退，界面一片空白。
    //这也是删除后必须做、而只刷新树不够的原因。
    m_pMatchListWidget->SetRefresh(true);
    m_pExonNavigatorWidget->SetRefresh(true);
    m_pBaseAlignTableWidget->SetRefresh(true);
    m_pMultiPeakWidget->SetRefresh(true);
    m_pSampleTreeWidget->SetTreeData();
}

void MainWindow::slotShowExportDlg()
{
    ReportDlg report(this);
    report.setVersion(VERSION); //新增
    report.exec();
}

void MainWindow::slotReset()
{   
    //样本/基因/是否 GSSP 均取自树节点，不再从文件名 split('_') 推断(原始命名无下划线会直接 return)
    if(m_str_SelectFile.isEmpty() || m_pSelectItem == nullptr)
    {
        return;
    }

    int isApproved = SoapTypingDB::GetInstance()->getMarkTypeBySampleName(m_str_SelectSample);
    if(isApproved == APPROVED || isApproved == -1)
    {
        QMessageBox::warning(this, tr("Soap Typing"),tr("Please unlock the sample as it was marked approved"));
        return;
    }
    QString str_type = m_pSelectItem->text(1); //普通文件为 "2F"/"UN"，GSSP 文件为 "Filter:xxx"
    bool bIsGssp = str_type.contains("Filter");
    QString info;
    info.append(QString("Exon %1\n").arg(str_type));
    if(bIsGssp)
    {
        info.append("Is Gssp file\n");
    }

    info.append(QString("File: %1\n").arg(m_str_SelectFile));
    info.append(QString("Would you like to reset this file?"));
    QMessageBox informationBox(this);
    informationBox.setWindowTitle(tr("SoapTyping"));
    informationBox.setIcon(QMessageBox::Information);
    informationBox.setText(info);
    informationBox.setStandardButtons(QMessageBox::Yes|QMessageBox::No);
    switch(informationBox.exec())
    {
    case QMessageBox::Yes:
    {
        //原来误把"文件名的第一段(样本名)"当文件名传进去，WHERE fileName=? 匹配不到任何行，Reset 从未生效
        SoapTypingDB::GetInstance()->resetFileByFileName(m_str_SelectFile, bIsGssp);
        slotChangeDB(m_str_SelectSample);
        break;
    }
    case QMessageBox::No:
        break;
    default:
        break;
    }
}

void MainWindow::slotMisPosForward()
{
    m_pExonNavigatorWidget->ActForward();
}

void MainWindow::slotMisPosBackward()
{
    m_pExonNavigatorWidget->ActBackward();
}

void MainWindow::slotMarkAllSampleApproved()
{
    QMessageBox informationBox(this);
    informationBox.setWindowTitle(tr("Soap Typing"));
    informationBox.setIcon(QMessageBox::Information);
    informationBox.setText(tr("Would you really like to Mark all samples as approved"));
    informationBox.setStandardButtons(QMessageBox::Yes|QMessageBox::No);
    switch(informationBox.exec())
    {
    case QMessageBox::Yes:
        SoapTypingDB::GetInstance()->markAllSampleApproved();
        m_pSampleTreeWidget->SetTreeData();
        break;
    case QMessageBox::No:
        break;
    default:
        break;
    }
}

void MainWindow::slotMarkAllSampleReviewed()
{
    QMessageBox informationBox(this);
    informationBox.setWindowTitle(tr("Soap Typing"));
    informationBox.setIcon(QMessageBox::Information);
    informationBox.setText(tr("Would you really like to Marked all samples as reviewed?"));
    informationBox.setStandardButtons(QMessageBox::Yes|QMessageBox::No);
    switch(informationBox.exec())
    {
    case QMessageBox::Yes:
    {
        int t = SoapTypingDB::GetInstance()->markAllSampleReviewed();
        if(t==1)
        {
            QMessageBox::warning(this, tr("Soap Typing"),tr("Please unlock the sample witch were marked approved"));
        }
        m_pSampleTreeWidget->SetTreeData();
        break;
    }
    case QMessageBox::No:
        return;
    default:
        return;
    }

}

void MainWindow::slotAlignPair()
{
    if(m_str_SelectFile.isEmpty() || m_str_SelectGene.isEmpty())
    {
        return;
    }
    QStringList typeResultList = m_pMatchListWidget->GetMatchList();
    QStringList typeResult;

    AllelePairDlg align(this);
    align.SetData(m_str_SelectGene);   //基因取自树节点，而非文件名第2段
    align.exec();
    QString allele1, allele2;
    align.getSelectAllele(allele1,allele2);
    if(!allele1.isEmpty()&&!allele2.isEmpty())
    {
        slotAllelePairChanged(allele1, allele2);
    }
}

void MainWindow::slotAlignLab()
{
    QString str_gene("A");
    if(!m_str_SelectGene.isEmpty())   //基因取自树节点；原来从文件名第2段取，原始命名会误落回默认的 "A"
    {
        str_gene = m_str_SelectGene;
    }

    AlignmentDlg dlg(this, m_str_GeneVer, str_gene);
    dlg.exec();
}

void MainWindow::slotUpdateDatabase()
{
    UpdateDataDlg dlg(this);
    dlg.exec();
}

void MainWindow::slotControl()
{
    SetDlg dlg(this);
    dlg.exec();
}

void MainWindow::slotSetExonTrim()
{
    ExonTimDlg exonTrimDlg(this);
    exonTrimDlg.exec();
}

void MainWindow::slotyRangeRoomUp()
{
    m_pMultiPeakWidget->AdjustPeakHeight(20);
}

void MainWindow::slotyRangeRoomDown()
{
    m_pMultiPeakWidget->AdjustPeakHeight(-20);
}

void MainWindow::slotyRoomUp()
{
    m_pMultiPeakWidget->AdjustPeakY(1);
}

void MainWindow::slotyRoomDown()
{
    m_pMultiPeakWidget->AdjustPeakY(-1);
}

void MainWindow::slotxRoomUp()
{
    m_pMultiPeakWidget->AdjustPeakX(2);
}

void MainWindow::slotxRoomDown()
{
    m_pMultiPeakWidget->AdjustPeakX(-2);
}

void MainWindow::slotResetRoom()
{
    m_pMultiPeakWidget->RestorePeak();
}

void MainWindow::slotApplyOne()
{
    ui->actionApply_All->setIconVisibleInMenu(false);
    ui->actionApply_One->setIconVisibleInMenu(true);
}

void MainWindow::slotApplyAll()
{
    ui->actionApply_All->setIconVisibleInMenu(true);
    ui->actionApply_One->setIconVisibleInMenu(false);
}

void MainWindow::slotAnalyseLater()
{
    ui->actionEdit_Multi->setIconVisibleInMenu(true);
    ui->actionEdit_One->setIconVisibleInMenu(false);
    ui->actionAnalyze->setEnabled(true);
}

void MainWindow::slotAnalyseNow()
{
    ui->actionEdit_Multi->setIconVisibleInMenu(false);
    ui->actionEdit_One->setIconVisibleInMenu(true);
    ui->actionAnalyze->setEnabled(false);
}

void MainWindow::slotanalyse()
{
    //ui->actionAnalyze->setEnabled(false);
    m_pMultiPeakWidget->slotActanalyze();
}

void MainWindow::slotAbout()
{
    QString dbVersion;
    SoapTypingDB::GetInstance()->getGeneVersion(dbVersion);
    if(dbVersion.trimmed().isEmpty())
        dbVersion = "N/A";
    QString aboutText = QString(
        "SoapTyping V%1\n"
        "Database (IMGT/HLA): %2\n"
        "Built with Qt %3\n"
        "Qt 6 port \xE2\x80\x94 enhanced fork\n\n"
        "Highlights:\n"
        "- Reports: readable HTML columns; Unconfirmed alleles flagged (U);\n"
        "  adjustable resolution (Fields) folds ambiguous results to N digits\n"
        "- Raw sequencer file names auto-normalized to the standard format\n"
        "- Settings / logs / database kept in Application Support; the app\n"
        "  bundle stays read-only and signed; archive folder is configurable\n"
        "- Database rebuild now marks rare alleles for every gene, not just\n"
        "  the first; GSSP exon reads from the database\n"
        "- Numerous crash, refresh and alignment fixes since the Qt 5 version\n\n"
        "Original Copyright (C) 2012-2013 BGI\n"
        "Open Source Project Improvement."
    ).arg(VERSION).arg(dbVersion).arg(QT_VERSION_STR);

    QMessageBox message(QMessageBox::NoIcon, "About SoapTyping Software",
                        aboutText,
                        QMessageBox::Ok,this);
    message.setIconPixmap(QPixmap(":/png/images/about.png"));

    message.exec();
}

void MainWindow::slotHelp()
{
    QFileInfo info("Documents/Help.pdf");
    if(info.exists())
    {
        bool ok= QDesktopServices::openUrl(QUrl(info.absoluteFilePath(), QUrl::TolerantMode));
        if(!ok)
        {
            QMessageBox::warning(this, "SoapTyping", QString("Can't open %1").arg(info.absoluteFilePath()));
        }
    }
    else
    {
        QDesktopServices::openUrl(QUrl("https://github.com/lanzegene-ctrl/SOAPTyping"));
    }
}

void MainWindow::slotAllelePairChanged(QString &allele1, QString &allele2)
{
    m_pBaseAlignTableWidget->SetAllelePairData(allele1, allele2);
}

void MainWindow::slotTypeMisMatchPostion(QSet<int> &typeMismatchPos, int /*type*/)
{
    m_pExonNavigatorWidget->SetTypeMisPos(typeMismatchPos);
}

void MainWindow::slotShowStatusBarMsg(const QString &msg)
{
    ui->statusbarright->setText(msg);
}

//由于峰图进行了编辑或变更，导致数据库发生变化，除峰图外，其他需要刷新
void MainWindow::slotChangeDB(const QString &str_samplename)
{
    Tipbox msg(this);
    //msg.setWindowFlags(Qt::WindowTitleHint | Qt::CustomizeWindowHint);
    msg.setText("Please wait for editing ...");
    QPushButton *btn = msg.addButton(QMessageBox::Ok);
    btn->setVisible(false);
    msg.doTask(str_samplename);
    msg.exec();
    m_bChangeDB = true;
    m_pMatchListWidget->SetRefresh(true);
    m_pExonNavigatorWidget->SetRefresh(true);
    m_pBaseAlignTableWidget->SetRefresh(true);
    m_pSampleTreeWidget->RefreshSelectSample(m_str_SelectSample);
    //slotSampleTreeItemChanged(m_pSelectItem, 0);

    //基因名取自树节点(m_str_SelectGene)，不能再用 m_str_SelectFile.split('_')：
    //测序仪原始命名的文件名不含下划线，会在此直接 return，导致 exclude/编辑后界面不刷新。
    if(m_str_SelectFile.isEmpty() || m_pSelectItem == nullptr || m_str_SelectGene.isEmpty())
    {
        return;
    }
    QString str_info = m_pSelectItem->text(1);
    QString str_gene = m_str_SelectGene;
    //m_pMatchListWidget->SetTableData(m_str_SelectSample, m_str_SelectFile, str_info, 0);
    m_pExonNavigatorWidget->SetExonData(m_str_SelectSample, str_gene);
    m_pBaseAlignTableWidget->SetAlignTableData(m_str_SelectSample,m_str_SelectFile, str_info, 0);
    m_pMatchListWidget->SetTableData(m_str_SelectSample, m_str_SelectFile, str_info, 0);
    m_pMatchListWidget->setAllelePairData();
}

//由于样品文件的删除，导致数据库发生变化，需要重新刷新界面
void MainWindow::slotChangeDBByFile(QVector<QString> &vec_samplename)
{
    foreach(const QString &str,vec_samplename)
    {
        AnalysisSampleThreadTask *pTask = new AnalysisSampleThreadTask(str);
        pTask->run();
        delete pTask;
    }

    m_pMatchListWidget->SetRefresh(true);
    m_pExonNavigatorWidget->SetRefresh(true);
    m_pBaseAlignTableWidget->SetRefresh(true);
    m_pMultiPeakWidget->SetRefresh(true);
    m_pSampleTreeWidget->SetTreeData();
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    QMessageBox informationBox;
    informationBox.setIcon(QMessageBox::Warning);
    informationBox.setText("Would you really like to quit?");
    informationBox.setStandardButtons(QMessageBox::Yes|QMessageBox::No);
    bool cls = true;
    switch(informationBox.exec())
    {
    case QMessageBox::Yes:
        cls = true;
        break;
    case QMessageBox::No:
        cls = false;
        break;
    default:
        cls = false;
        break;
    }
    if(!cls)
    {
        e->ignore();
    }
}

void MainWindow::slotClearAll()
{
    m_pMatchListWidget->ClearTable();
    m_pExonNavigatorWidget->ClearExonNav();
    m_pExonNavigatorWidget->update();
    m_pBaseAlignTableWidget->ClearBaseAlignTable();
    m_pMultiPeakWidget->ClearMultiPeak();
    m_pMultiPeakWidget->update();
    slotShowStatusBarMsg(QString("Ready"));
    m_str_SelectFile.clear();
    m_str_SelectSample.clear();
}

void MainWindow::slotPeakAct(int type)
{
    switch (type)
    {
    case 1:
        slotApplyOne();
        break;
    case 2:
        slotApplyAll();
        break;
    case 3:
        slotAnalyseLater();
        break;
    case 4:
        slotAnalyseNow();
        break;
    default:
        break;
    }

}


Tipbox::Tipbox(QWidget *parent):
QMessageBox(parent)
{
}

Tipbox::~Tipbox()
{

}

void Tipbox::doTask(const QString &str_samplename)
{
    AnalysisSampleThreadTask *task = new AnalysisSampleThreadTask(str_samplename);
    connect(task, &AnalysisSampleThreadTask::analysisfinished, this, &Tipbox::close);
    QThreadPool::globalInstance()->start(task);
}


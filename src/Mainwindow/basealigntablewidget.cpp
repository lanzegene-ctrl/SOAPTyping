#include "basealigntablewidget.h"
#include <QHeaderView>
#include "DataBase/soaptypingdb.h"
#include "Core/core.h"
#include <QDebug>
#include <QScrollBar>
#include "log/log.h"

//表格尺寸的唯一来源。改这里即可，别处一律通过 columnViewportPosition() 等接口
//向表格询问坐标，切勿再手算(历史上 MainWindow 手写过 列宽25/列0宽240，
//与此处的实际值脱节后造成点击定位随列号累积偏移)。
namespace {
const int BASE_COLUMN_WIDTH = 20;   //碱基列列宽
const int NAME_COLUMN_WIDTH = 230;  //列0(等位基因名)列宽
const int ROW_HEIGHT        = 20;   //行高，同时用于表头高度

//对齐表的行定义。每行的颜色是它的语义标识(区分不同序列)，不是装饰，故留在代码里
//按行号索引，而非放进 qss——qss 无法按行号选中表格单元。改配色只需动这张表。
struct AlignRow
{
    const char *label; //列0 的行名；空串表示该行内容由运行时填充
    QColor fg;         //前景(文字)色；无效色表示该行不着色，沿用默认
    QColor bg;         //背景色
};

const int TINT_ALPHA = 51; //行底色 = 行前景色的 20% 透明度

//型别比对结果行上，错配位点的高亮配色(红底白字)
const QColor MISMATCH_FG(255, 255, 255);
const QColor MISMATCH_BG(255,   0,   0);

QColor tinted(const QColor &fg)
{
    return QColor(fg.red(), fg.green(), fg.blue(), TINT_ALPHA);
}

const QVector<AlignRow> &alignRows()
{
    static const QVector<AlignRow> rows = []{
        const QColor teal  (  0, 169, 157);
        const QColor brown (140,  98,  57);
        const QColor blue  (  0, 113, 188);
        const QColor orange(247, 147,  30);
        const QColor purple(102,  45, 145);
        const QColor green ( 57, 181,  74);
        const QColor pink  (237,  30, 121);
        return QVector<AlignRow>{
            {"  Consensus Sequence",  teal,     tinted(teal)},
            {"  Forward Sequence",    brown,    tinted(brown)},
            {"  Reverse Sequence",    blue,     tinted(blue)},
            {"  GSSP Sequence",       orange,   tinted(orange)},
            {"  Consensus Alignment", purple,   tinted(purple)},
            {"  Pattern Sequence",    green,    tinted(green)},
            {"",                      pink,     QColor(223, 223, 223)}, //型别比对结果：中性灰底
            {"",                      QColor(), QColor()},              //等位基因1：运行时着色
            {"",                      QColor(), QColor()},              //等位基因2：运行时着色
        };
    }();
    return rows;
}
}

BaseAlignTableWidget::BaseAlignTableWidget()
{
    m_iRowNum = alignRows().size(); //行数即行定义表的长度，二者不会脱节
    m_iColNum = 1200;
    m_bRefresh = false;
    InitUI();
}


BaseAlignTableWidget::~BaseAlignTableWidget()
{

}

void BaseAlignTableWidget::InitUI()
{
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setSelectionBehavior(QAbstractItemView::SelectColumns);
    verticalHeader()->setVisible(false);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setContextMenuPolicy(Qt::NoContextMenu);
    horizontalHeader()->setStretchLastSection(true);
    setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    verticalHeader()->setDefaultSectionSize(ROW_HEIGHT); //设置行高
    horizontalHeader()->setFixedHeight(ROW_HEIGHT); //设置表头的高度
    horizontalHeader()->setHighlightSections(false);
    setRowCount(m_iRowNum);
    setColumnCount(m_iColNum);

    for(int i=1; i<m_iColNum; i++)
    {
        this->setColumnWidth(i,BASE_COLUMN_WIDTH);
        m_sl_defaulthead<<"";
    }

    setColumnWidth(0,NAME_COLUMN_WIDTH);
    setHorizontalHeaderLabels(m_sl_defaulthead);


    for(int i=0; i<m_iRowNum; i++)
    {
        setRowHeight(i,ROW_HEIGHT);
        const AlignRow &style = alignRows().at(i);
        for(int j=0; j<m_iColNum; j++)
        {
            QTableWidgetItem *itemArray = new QTableWidgetItem;
            itemArray->setTextAlignment(j == 0 ? (Qt::AlignLeft|Qt::AlignVCenter)
                                               : Qt::AlignCenter);
            this->setItem(i, j, itemArray);

            if(style.fg.isValid()) //等位基因行不在此着色，留给 SetAllelePairData
            {
                itemArray->setForeground(style.fg);
                itemArray->setBackground(style.bg);
            }
        }
    }

    QFont font;
    font.setBold(true);
    font.setPointSize(12);
    for(int i=0; i<m_iRowNum; i++)
    {
        item(i, 0)->setFont(font);
        item(i, 0)->setText(QString::fromLatin1(alignRows().at(i).label));
    }


    m_topTableView = new QTableView(this);
    m_topTableView->setFocusPolicy(Qt::NoFocus);
    m_topTableView->verticalHeader()->hide();
    m_topTableView->setModel(model());
    m_topTableView->setStyleSheet("QTableView { border: none;}");
    m_topTableView->horizontalHeader()->setFixedHeight(ROW_HEIGHT);

    for(int i=0;i<m_iRowNum;i++){
        m_topTableView->setRowHeight(i,ROW_HEIGHT);
    }
    m_topTableView->setColumnWidth(0,columnWidth(0));

    m_topTableView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_topTableView->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    updateTopTableViewGeometry();

    setVerticalScrollMode(ScrollPerPixel);
    m_topTableView->setVerticalScrollMode(ScrollPerPixel);

    connect(m_topTableView->verticalScrollBar(), &QAbstractSlider::valueChanged,
                verticalScrollBar(), &QAbstractSlider::setValue);
    connect(verticalScrollBar(), &QAbstractSlider::valueChanged,
                m_topTableView->verticalScrollBar(), &QAbstractSlider::setValue);
    m_topTableView->hide();

    connect(horizontalScrollBar(), &QScrollBar::sliderPressed, this, &BaseAlignTableWidget::slotsliderPressed);
    connect(horizontalScrollBar(), &QScrollBar::sliderReleased, this, &BaseAlignTableWidget::slotsliderReleased);
}

void BaseAlignTableWidget::scrollColumnToViewportX(int column, int viewportX)
{
    //columnViewportPosition() 是相对视口的坐标(已计入滚动)，加回当前滚动值得到内容坐标，
    //再减去期望的视口横坐标即为新的滚动值。表格是 ScrollPerPixel，滚动条的值即像素。
    QScrollBar *hbar = horizontalScrollBar();
    hbar->setSliderPosition(columnViewportPosition(column) + hbar->value() - viewportX);
}

void BaseAlignTableWidget::scrollColumnToLeft(int column)
{
    //列0 由 m_topTableView 冻结覆盖在最左侧，故"视野最左"是名称列的右边缘
    scrollColumnToViewportX(column, NAME_COLUMN_WIDTH);
}

void BaseAlignTableWidget::updateTopTableViewGeometry()
{
    m_topTableView->setGeometry(verticalHeader()->width()+frameWidth()
                                ,frameWidth()
                                ,columnWidth(0)
                                ,viewport()->height()+horizontalHeader()->height());
}

void BaseAlignTableWidget::resizeEvent(QResizeEvent *event)
{
    QTableView::resizeEvent(event);
    updateTopTableViewGeometry();
}


void BaseAlignTableWidget::ClearBaseAlignTable()
{
    clearBaseAlignTableSampleItem();
    m_BaseAlignSampleInfo.clear();
}

void BaseAlignTableWidget::SetAlignTableData(QString &str_samplename,  QString &str_file,
                                             QString str_info, int col)
{
    LOG_DEBUG("%s",str_file.toStdString().c_str());
    m_str_file = str_file;
    m_str_info = str_info;
    m_i_col = col;

    if(!m_bRefresh)//如果不要求刷新，需要判断是否切换了样品
    {
        if(m_str_SampleName == str_samplename)
        {
            return; //样品没变，无需重建
        }
    }
    else
    {
        m_bRefresh = false;
    }

    //两条分支都必须同步，否则走 m_bRefresh 分支时成员会停在上一个样品上
    m_str_SampleName = str_samplename;

    ClearBaseAlignTable();

    SoapTypingDB::GetInstance()->getBaseAlignSampleInfo(str_samplename, m_BaseAlignSampleInfo);
    int i_startColumn = 1;
    if(m_BaseAlignSampleInfo.alignStartPos == m_BaseAlignSampleInfo.alignEndPos)
    {
        return;
    }

    QStringList header;
    header<<str_samplename;
    getTableHead(header, m_BaseAlignSampleInfo.alignEndPos - m_BaseAlignSampleInfo.alignStartPos, m_BaseAlignSampleInfo.alignStartPos);
    setHorizontalHeaderLabels(header);
    const int alignStart = m_BaseAlignSampleInfo.alignStartPos;
    const int seqLen = m_BaseAlignSampleInfo.consensusSeq.size();
    // 列上限保护：表固定 m_iColNum 列，超出的列 item() 会返回空指针，须裁剪避免崩溃
    QString &line = m_BaseAlignSampleInfo.consensusSeq;
    for(int i=0; i<line.size() && i+i_startColumn<m_iColNum; i++)
    {
        item(0, i+i_startColumn)->setText(line.at(i));
        item(4, i+i_startColumn)->setText("-");
    }

    line = m_BaseAlignSampleInfo.forwardSeq;
    for(int i=0; i<line.size() && i+i_startColumn<m_iColNum; i++)
    {
        if(line.at(i)!='-')
        {
            item(1, i+i_startColumn)->setText(line.at(i));
        }
    }
    line = m_BaseAlignSampleInfo.reverseSeq;
    for(int i=0; i<line.size() && i+i_startColumn<m_iColNum; i++)
    {
        if(line.at(i)!='-')
        {
            this->item(2, i+i_startColumn)->setText(line.at(i));
        }
    }
    line = m_BaseAlignSampleInfo.patternSeq;
    for(int i=0; i<line.size() && i+i_startColumn<m_iColNum; i++)
    {
        if(line.at(i)!='-')
        {
            item(5, i+i_startColumn)->setText(line.at(i));
        }
    }

    for(QSet<int>::iterator it=m_BaseAlignSampleInfo.editPostion.begin(); it!=m_BaseAlignSampleInfo.editPostion.end(); it++)
    {
        //编辑位点是绝对位置，须减 alignStartPos 转为相对下标/列(原代码漏减，会错列并越界)
        int rel = (*it) - alignStart;
        int col = rel + i_startColumn;
        if(rel < 0 || rel >= seqLen || col >= m_iColNum)
            continue;
        char A = m_BaseAlignSampleInfo.forwardSeq[rel].toLatin1();
        char B = m_BaseAlignSampleInfo.reverseSeq[rel].toLatin1();
        char C = Core::GetInstance()->mergeBases(A, B);
        item(4, col)->setText(QString("%1").arg(C));
    }

    for(QSet<int>::iterator it=m_BaseAlignSampleInfo.frMisMatchPostion.begin(); it!=m_BaseAlignSampleInfo.frMisMatchPostion.end(); it++)
    {
        int rel = (*it) - alignStart;
        int col = rel + i_startColumn;
        if(rel < 0 || rel >= seqLen || col >= m_iColNum)
            continue;
        char A = m_BaseAlignSampleInfo.forwardSeq[rel].toLatin1();
        char B = m_BaseAlignSampleInfo.reverseSeq[rel].toLatin1();
        char C = Core::GetInstance()->mergeBases(A, B);
        item(4, col)->setText(QString("%1").arg(C));
    }

    for(QSet<int>::iterator it=m_BaseAlignSampleInfo.pcMisMatchPostion.begin(); it!=m_BaseAlignSampleInfo.pcMisMatchPostion.end(); it++)
    {
        int rel = (*it) - alignStart;
        int col = rel + i_startColumn;
        if(rel < 0 || rel >= seqLen || col >= m_iColNum)
            continue;
        char A = m_BaseAlignSampleInfo.forwardSeq[rel].toLatin1();
        char B = m_BaseAlignSampleInfo.reverseSeq[rel].toLatin1();
        char C = Core::GetInstance()->mergeBases(A, B);
        item(4, col)->setText(QString("%1").arg(C));
    }

    for(QMap<QString, BaseAlignGsspInfo>::iterator it=m_BaseAlignSampleInfo.gsspInfoMap.begin(); it!=m_BaseAlignSampleInfo.gsspInfoMap.end(); it++)
    {
        BaseAlignGsspInfo &info = it.value();
        line = info.gsspFileSeq;
        for(int i=0; i<line.size(); i++)
        {
            int col = i+info.gsspFileAlignStartPos - alignStart + i_startColumn;
            if(col < i_startColumn || col >= m_iColNum)
                continue;
            if(line.at(i)!='-')
            {
                item(3, col)->setText(line.at(i));
            }
        }
        //line = info.gsspSeq;
        //for(int i=0; i<line.size(); i++)
        //{
            //item(3, info.gsspPostion - m_BaseAlignSampleInfo.alignStartPos + i_startColumn)->setText(info.gsspSeq);
        //}
    }
}

void BaseAlignTableWidget::clearBaseAlignTableSampleItem()
{
    this->setHorizontalHeaderLabels(m_sl_defaulthead);
    item(6, 0)->setText("");
    item(7, 0)->setText("");
    item(8, 0)->setText("");
    for(int i=1; i<m_iColNum; i++)
    {
        item(0, i)->setText("");
        item(1, i)->setText("");
        item(2, i)->setText("");
        item(3, i)->setText("");
        item(4, i)->setText("");
        item(4, i)->setBackground(alignRows().at(4).bg);
        item(5, i)->setText("");
        item(6, i)->setText("");
        item(6, i)->setBackground(alignRows().at(6).bg);
        item(7, i)->setText("");
        item(8, i)->setText("");
    }
}

void BaseAlignTableWidget::getTableHead(QStringList &head, int length, int start)
{
    bool startWithNull = false;
    start += 1;
    for(int i=0; i<length; i++)
    {
        int pos = i + start;
        int TPos = (pos+2) / 1000;
        int HPos = ((pos+1) % 1000) / 100;
        int DPos = (pos % 100) / 10;
        int Ipos = (pos-1) % 10;
        if(pos/100)
        {
            Ipos = (pos-2) % 10;
        }
        switch(Ipos)
        {
        case 1:
            if(startWithNull)
            {
                head<<QString("%1").arg(1);
            }
            else
            {
                head<<QString("");
            }
            break;
        case 0:
            if(startWithNull&&(HPos>0 || TPos >0 || DPos >0))
            {
                head<<QString("%1").arg(DPos);
            }
            else
            {
                head<<"";
            }
            break;
        case 9:
            if(startWithNull&&(TPos>0 || HPos>0))
            {
                head<<QString("%1").arg(HPos);
            }
            else
            {
                head<<"";
            }
            break;
        case 8:
            if(TPos>0&&startWithNull)
            {
                head<<QString("%1").arg(TPos);
            }
            else
            {
                head<<"";
            }
            break;
        default:
            startWithNull = true;
            head<<"";
        }
    }

    if(m_iColNum>length+1)
    {
        for(int i=length+1; i<m_iColNum; i++)
        {
            head<<"";
        }
    }
}

void BaseAlignTableWidget::SetAllelePairData(QString &allele1, QString &allele2)
{
    if(allele1.isEmpty() || allele2.isEmpty())
    {
        return;
    }

    for(int i=1; i<m_iColNum; i++)
    {
        this->item(6, i)->setText("");
        this->item(7, i)->setText("");
        this->item(8, i)->setText("");
        this->item(6, i)->setBackground(alignRows().at(6).bg);
    }

    QByteArray allele1Seq, allele2Seq, result;
    SoapTypingDB::GetInstance()->getAlleleSequence(allele1, allele1Seq, m_BaseAlignSampleInfo.alignStartPos,
                      m_BaseAlignSampleInfo.alignEndPos-m_BaseAlignSampleInfo.alignStartPos);
    if(allele1 == allele2)
    {
        allele2Seq = allele1Seq;
    }
    else
    {
        SoapTypingDB::GetInstance()->getAlleleSequence(allele2, allele2Seq, m_BaseAlignSampleInfo.alignStartPos,
                                              m_BaseAlignSampleInfo.alignEndPos-m_BaseAlignSampleInfo.alignStartPos);
    }
    result.fill('-', allele1Seq.size());
    QSet<int> misMatch;
    if(m_str_info.contains("Filter") && m_i_col != 1)//文件是gssp文件，且选中的不是第1列
    {
        QMap<QString, BaseAlignGsspInfo>::iterator it = m_BaseAlignSampleInfo.gsspInfoMap.find(m_str_file);
        if(it != m_BaseAlignSampleInfo.gsspInfoMap.end())
        {
            QByteArray gsspSeq = it.value().gsspFileSeq.toLatin1();
            getTypeAlignResult(result.data(), gsspSeq.data(), allele1Seq.data(),
                               allele2Seq.data(), misMatch, m_BaseAlignSampleInfo.alignStartPos,
                               it.value().gsspFileAlignStartPos);
        }
    }
    else
    {
        QByteArray patternSeq = m_BaseAlignSampleInfo.patternSeq.toLatin1();
//        getTypeAlignResult(result.data(), patternSeq.data(), allele1Seq.data(),
//                           allele2Seq.data(), misMatch, m_BaseAlignSampleInfo.alignStartPos,
//                           m_BaseAlignSampleInfo.alignStartPos);
        getTypeResult(result.data(), patternSeq.data(), allele1Seq.data(),
                      allele2Seq.data(), misMatch, m_BaseAlignSampleInfo.alignStartPos);
    }

    QString results = QString(result);
    QString allele1Seqs = QString(allele1Seq);
    QString allele2Seqs = QString(allele2Seq);
    for(int i=0; i<result.size() && i+1<m_iColNum; i++)  //列上限保护
    {
        this->item(6, i+1)->setText(results.at(i));
        this->item(7, i+1)->setText(allele1Seqs.at(i));
        this->item(8, i+1)->setText(allele2Seqs.at(i));
    }
    this->item(6, 0)->setText("  Type Result");
    this->item(7, 0)->setText("  "+allele1);
    this->item(8, 0)->setText("  "+allele2);

    for(QSet<int>::iterator it=misMatch.begin(); it!=misMatch.end(); it++)
    {
        int col = (*it)-m_BaseAlignSampleInfo.alignStartPos+1;
        if(col < 1 || col >= m_iColNum)
            continue;
        this->item(6, col)->setForeground(MISMATCH_FG);
        this->item(6, col)->setBackground(MISMATCH_BG);
    }
    //if(misMatch.size()>0)
    {
        emit signalTypeMisMatchPosition(misMatch, 0);
    }
}

void BaseAlignTableWidget::getTypeResult(char *result, char *pattern, char *alleleSeq1, char *alleleSeq2,
                                         QSet<int> &misMatch, int alignStart)
{
    int size =strlen(pattern);
    for(int i=0; i<size; i++)
    {
        if(pattern[i]=='-' || pattern[i]=='N')
        {
            continue;
        }

        if(alleleSeq1[i] == '*')
        {
            if(alleleSeq2[i] != '*')
            {
                if(!Core::GetInstance()->isEqualPC(pattern[i], alleleSeq2[i]))
                {
                    result[i]=alleleSeq2[i];
                    misMatch.insert(i+alignStart);
                }
            }
            continue;
        }

        if(alleleSeq2[i] == '*')
        {
            if(!Core::GetInstance()->isEqualPC(pattern[i], alleleSeq1[i]))
            {
                result[i]=alleleSeq1[i];
                misMatch.insert(i+alignStart);
            }
            continue;
        }

        if(alleleSeq1[i] == alleleSeq2[i])
        {
            if(pattern[i] != alleleSeq1[i])
            {
                result[i]=alleleSeq1[i];
                misMatch.insert(i+alignStart);
            }
            continue;
        }

        bool ret1 = Core::GetInstance()->isEqualPC(pattern[i], alleleSeq1[i]);
        bool ret2 = Core::GetInstance()->isEqualPC(pattern[i], alleleSeq2[i]);
        if(!ret1 || !ret2)
        {
            result[i]=alleleSeq1[i];
            misMatch.insert(i+alignStart);
        }
    }
}

void BaseAlignTableWidget::getTypeAlignResult(char *result, char *pattern, char *alleleSeq1, char *alleleSeq2,
                                              QSet<int> &misMatch, int alignStart1, int alignStart2)
{
    int size =strlen(pattern);
    int num = alignStart2 - alignStart1;
    int lim = (int)strlen(alleleSeq1); //result/allele 缓冲区长度，i+num 须落在其内
    for(int i=0; i<size; i++)
    {
        if(pattern[i]=='-')
            continue;
        if(i+num < 0 || i+num >= lim) //越界保护(gssp 对齐偏移较大时 i+num 可能超界)
            continue;
        if(alleleSeq1[i+num] == '*')
        {
            if(alleleSeq2[i+num]=='*')
                continue;
            else if (alleleSeq2[i+num] != pattern[i])
            {
                result[i+num]=alleleSeq2[i+num];
                misMatch.insert(i+alignStart2);
            }
        }
        else
        {
            if(alleleSeq2[i+num]=='*' || alleleSeq1[i+num]==alleleSeq2[i+num])
            {
                if(alleleSeq1[i+num] != pattern[i])
                {
                    result[i+num]=alleleSeq1[i+num];
                    misMatch.insert(i+alignStart2);
                }
            }
            else
            {
                char A = Core::GetInstance()->mergeBases(alleleSeq1[i+num],alleleSeq2[i+num]);
                if(A != pattern[i])
                {
                    result[i+num]=A;
                    misMatch.insert(i+alignStart2);
                }
            }
        }
    }
}

void BaseAlignTableWidget::slotsliderPressed()
{
    qDebug()<<horizontalScrollBar()->value();
    m_topTableView->show();
}

void BaseAlignTableWidget::slotsliderReleased()
{
    m_topTableView->hide();
}

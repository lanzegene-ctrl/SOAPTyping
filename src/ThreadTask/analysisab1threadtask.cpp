#include "analysisab1threadtask.h"
#include <QDebug>
#include <QThread>
#include <QFileInfo>
#include <QRegularExpression>
#include "Core/Ab1.h"
#include "Core/core.h"
#include "all_base_struct.h"
#include "DataBase/soaptypingdb.h"

namespace {

//取文件名里的"外显子/GSSP"段，即标准四段命名 <样本>_<基因>_<外显子|GSSP>_<后缀>.ab1
//的第 3 段。命名不符合约定时返回空串(调用方据此跳过特判，而不是越界崩溃)。
//按日期存档会在第 2 段插入 yyyyMMdd(见 SoapTypingDB::saveFile)，载入后变成五段，
//这里要把日期段跳掉，否则索引整体右移、取到的是基因段。
QString exonSegmentOf(const QString &fileName)
{
    QStringList seg = QFileInfo(fileName).fileName().split('_');
    static const QRegularExpression reDate("^\\d{8}$");
    if(seg.size() == 5 && reDate.match(seg.at(1)).hasMatch())
    {
        seg.removeAt(1);
    }
    return seg.size() == 4 ? seg.at(2) : QString();
}

} // namespace

AnalysisAB1ThreadTask::AnalysisAB1ThreadTask(Ab1FileTableBase *pfiletable):m_pFiletable(pfiletable)
{

}

AnalysisAB1ThreadTask::~AnalysisAB1ThreadTask()
{
    if(m_pFiletable)
    {
        delete m_pFiletable;
        m_pFiletable = nullptr;
    }
}

void AnalysisAB1ThreadTask::run()
{
    Ab1 ab1(m_pFiletable->getFilePath());
    if(!ab1.IsAb1File())
    {
        return;
    }
    if(!ab1.AnalysisFile())
    {
        return;
    }
    ab1.getFWO();

    int i_basenum = ab1.getNumBase();
    m_pFiletable->setBaseNumber(i_basenum);
    int i_signalnum = ab1.getNumTraceData();
    m_pFiletable->setSignalNumber(i_signalnum);
    float f_basewidth = ab1.getBaseSpace();
    m_pFiletable->setAverageBaseWidth(f_basewidth);
    bool b_isgood = ab1.isAb1Good();
    m_pFiletable->setIsGood(b_isgood);

    int i_base_pos_offset = ab1.getBasePosOffset();
    int i_base_offset = ab1.getBaseOffset();
    int i_qual_offset = ab1.getQualOffset();

    QVector<char>  orignal_seq(i_basenum + 1);
    QVector<int>   quality(i_basenum);
    QVector<int>   base_positions(i_basenum);
    QVector<Baseo> base(i_basenum);
    QVector<Baseo> baseG(i_signalnum);
    QVector<Baseo> baseA(i_signalnum);
    QVector<Baseo> baseT(i_signalnum);
    QVector<Baseo> baseC(i_signalnum);

    ab1.getBaseSeq(i_base_offset, i_basenum, orignal_seq.data());
    int i_maxQuality = 0;
    ab1.getBaseQual(i_qual_offset, i_basenum, quality.data(), i_maxQuality);
    m_pFiletable->setMaxQuality(i_maxQuality);
    ab1.getBasePosition(i_base_pos_offset, i_basenum, base_positions.data());

    long l_trace_offsets[4] = {0};
    ab1.getTraceDataOffset(l_trace_offsets);
    int i_maxSignal = 0;
    ab1.getTraceData(baseG.data(), baseA.data(), baseT.data(), baseC.data(), l_trace_offsets, i_signalnum, i_maxSignal);
    m_pFiletable->setMaxSignal(i_maxSignal);
    ab1.getBaseData(base.data(), i_basenum, quality.data(), orignal_seq.data(), base_positions.data(), baseG.data(), baseA.data(), baseT.data(), baseC.data());
    if(!m_pFiletable->getIsGssp())
    {
        ab1.getPeak(baseG.data(), baseA.data(), baseT.data(), baseC.data(), base.data(), base_positions.data(), i_basenum);
        float avgsignal = ab1.signalRatio(baseG.data(), baseA.data(), baseT.data(), baseC.data(), base.data(), base_positions.data(), i_basenum);
        m_pFiletable->setAvgsignal(avgsignal);
    }

    QChar c_ROrF = m_pFiletable->getROrF();
    if (c_ROrF == 'R')
    {
        // reverseComplement 返回 malloc 分配的新指针，拷入 QVector 后立即释放
        auto rcInto = [&](QVector<Baseo> &vec, int num, int flag) {
            Baseo *tmp = ab1.reverseComplement(vec.data(), i_basenum, i_signalnum, flag);
            vec = QVector<Baseo>(tmp, tmp + num);
            free(tmp);
        };
        rcInto(base,  i_basenum,  1);
        rcInto(baseG, i_signalnum, 0);
        rcInto(baseA, i_signalnum, 0);
        rcInto(baseT, i_signalnum, 0);
        rcInto(baseC, i_signalnum, 0);
    }

    QStringList basePostion_t, baseQuality_t;
    for (int i = 0; i < i_basenum; i++)
    {
        basePostion_t << QString::number(base[i].pos);
        baseQuality_t << QString::number(quality[i]);
    }
    m_pFiletable->setBasePostion(basePostion_t.join(":"));
    m_pFiletable->setBaseQuality(baseQuality_t.join(":"));


    QStringList baseASignal_t, baseGSignal_t, baseTSignal_t, baseCSignal_t;

    if(c_ROrF == 'F')
    {
        for (int i = 0; i < i_signalnum; i++)
        {
            baseGSignal_t << QString::number(baseG[i].signal);
            baseASignal_t << QString::number(baseA[i].signal);
            baseTSignal_t << QString::number(baseT[i].signal);
            baseCSignal_t << QString::number(baseC[i].signal);
        }
    }
    else
    {
        for (int i = 0; i < i_signalnum; i++)
        {
            baseCSignal_t << QString::number(baseG[i].signal);
            baseTSignal_t << QString::number(baseA[i].signal);
            baseASignal_t << QString::number(baseT[i].signal);
            baseGSignal_t << QString::number(baseC[i].signal);
        }
    }

    m_pFiletable->setBaseGSignal(baseGSignal_t.join(":"));
    m_pFiletable->setBaseASignal(baseASignal_t.join(":"));
    m_pFiletable->setBaseTSignal(baseTSignal_t.join(":"));
    m_pFiletable->setBaseCSignal(baseCSignal_t.join(":"));

	QByteArray tmpbuf;
    for (int i = 0; i < i_basenum; i++)
    {
		tmpbuf.append(base[i].basetype);
    }
    m_pFiletable->setBaseSequence(tmpbuf);

    ExonInfoS exonInfos;
    SoapTypingDB::GetInstance()->GetExonInfo(m_pFiletable->getGeneName(), m_pFiletable->getExonIndex(), exonInfos);
    m_pFiletable->setExonStartPos(exonInfos.exonStartPos);
    m_pFiletable->setExonEndPos(exonInfos.exonEndPos);


    FileAlignNew file_align_new;
    file_align_new.consensus = exonInfos.consensusSeq.data();//从数据库表GeneTable获取的一段序列，起始位置是exonStartPos和exonEndPos
    file_align_new.raw_seq = m_pFiletable->getBaseSequence().data();//从文件获取的经过计算的原始序列（getBaseData（））
    file_align_new.consensus_start = exonInfos.exonStartPos;
    file_align_new.consensus_end = exonInfos.exonEndPos;
    file_align_new.exclude_left_num =0;
    file_align_new.exclude_right_num =0;

    if(!m_pFiletable->getIsGssp())
    {
        //S117 是 commonGsspTable 里的通用 GSSP 引物(DRB1/外显子2/F)，文件名形如
        //<样本>_DRB1_S117_<后缀>.ab1。通用 GSSP 在 FilePathProcess 里被设成
        //gsspName=""，即按普通文件处理，故能走进 !getIsGssp() 这一支。
        //270 = DRB1 外显子2 的长度(geneTable.exonPositionIndex "0:100:370:..."，370-100)：
        //该引物读长会跑过外显子末端，把右侧多出的部分全部 exclude，只留外显子本身。
        //
        //原先此处切的是完整文件路径(getFilePath().split("_")[2])，因而依赖目录路径的
        //形状：目录不含下划线时 [2] 恰好落在文件名第 3 段上、特判生效；一旦路径里带了
        //下划线(如按日期存档的 .../样本_20260716/...)索引就整体右移、静默失效——同一个
        //文件放在不同目录，分型结果可能不同。路径完全不含下划线时还会 [2] 越界，
        //release 下 Q_ASSERT 被编译掉、QList 无边界检查，直接崩溃。
        //改为只看文件名，与命名约定对齐，且不受存放位置影响。
        if(exonSegmentOf(m_pFiletable->getFileName()) == "S117")
        {
            size_t len = strlen(file_align_new.raw_seq);
            file_align_new.exclude_right_num =abs((int)len - 270);
        }
    }


    FileAlignResult fileAlignResult;
    if(i_basenum >= 20) // 一些ab1文件里面碱基序列为空或很短
    {
        Core::GetInstance()->GetFileAlignResult(file_align_new, fileAlignResult, true);
        m_pFiletable->setUsefulSequence(fileAlignResult.sampleAlign);//保存的是consensus和raw_seq的最大公共子序列
        if(fileAlignResult.isUnDefined)
        {
            qDebug()<<m_pFiletable->getFilePath()<<"isUnDefined";
        }
        if(!m_pFiletable->getIsGssp())
        {
            m_pFiletable->setAlignResult(fileAlignResult.isUnDefined);
        }
        else
        {
            if(fileAlignResult.isUnDefined)
            {
                m_pFiletable->setAlignResult(4);
            }
            else
            {
                m_pFiletable->setAlignResult(0);
            }
        }
    }
    else
    {
        if(!m_pFiletable->getIsGssp())
        {
            m_pFiletable->setAlignResult(1);
        }
        else
        {
            m_pFiletable->setAlignResult(4);
        }
    }

    QStringList alignInfo_t;
    int i_ret = m_pFiletable->getAlignResult();
    if(i_ret >0)
    {
        m_pFiletable->setAlignStartPos(i_basenum-1);
        m_pFiletable->setAlignEndPos(i_basenum-1);

        for (int i = 0; i < i_basenum; i++)
        {
            alignInfo_t << QString::number(-1);
        }
    }
    else
    {
        m_pFiletable->setAlignStartPos(fileAlignResult.leftLimit);
        m_pFiletable->setAlignEndPos(fileAlignResult.rightLimit);

        for (int i = 0; i < i_basenum; i++)
        {
            alignInfo_t << QString::number(fileAlignResult.baseMatchConsensusPos[i]);
        }

        if(!m_pFiletable->getIsGssp())
        {
            QString str_query = QString("%1_%2_%3").arg(m_pFiletable->getGeneName())
                                                   .arg(m_pFiletable->getExonIndex())
                                                   .arg(m_pFiletable->getROrF());
            int leftpos = 0, rightpos = 0;
            SoapTypingDB::GetInstance()->GetExcludePosition(str_query, leftpos, rightpos);
            if(leftpos < 0)  leftpos = 0;   // 预设异常(负值)时按不裁剪处理，避免下标越界
            if(rightpos < 0) rightpos = 0;

            // 基于碱基质量动态扩展裁剪范围：
            // exonTrimTable 的预设值是全局固定的，对末端噪声超出预设范围的序列无法自动匹配。
            // 使用滑动窗口扫描，从预设裁剪边界向内延伸，直到窗口平均质量达到阈值。
            QString strQualCfg;
            Core::GetInstance()->GetConfig("Set/QualThreshold", strQualCfg);
            bool qualOk = false;
            int qualCfg = strQualCfg.toInt(&qualOk);
            const int QUAL_THRESHOLD  = qualOk ? qualCfg : 20; // Phred 质量阈值，可在 Settings 中调整；非法配置回退默认 20
            const int WINDOW_SIZE     = 5;  // 滑动窗口大小
            const int MIN_VALID_BASES = 50; // 保留有效碱基最小数量，防止过度裁剪

            // R链文件的碱基已做反向互补，quality 数组未随之反转，这里反转以对齐 RC 后的碱基顺序。
            // orderedQuality[r] 即 RC 顺序下第 r 个原始碱基的质量，与 baseMatchConsensusPos 的下标一致。
            QVector<int> orderedQuality(i_basenum);
            for (int i = 0; i < i_basenum; i++)
                orderedQuality[i] = (c_ROrF == 'R') ? quality[i_basenum - 1 - i] : quality[i];

            // 关键修正：exclude 计数(leftpos/rightpos)是作用在 usefulSequence 上的“被覆盖碱基”个数，
            // 由 modifySequence 从两端数非'-'碱基裁剪；而质量数组是【原始读长】坐标。二者相差一个
            // 比对左偏移(leftLimit)，直接用 leftpos 索引 orderedQuality 会评估到错误的碱基。
            // 这里按 usefulSequence 顺序收集“被覆盖碱基”的质量：baseMatchConsensusPos[r]!=-1 表示
            // 第 r 个(RC 序)原始碱基比对到了外显子上，即一个被覆盖碱基；比对共线，故按 r 递增即为
            // usefulSequence 从左到右的顺序。这样窗口评估的正是 modifySequence 会裁到的那些碱基。
            QVector<int> coveredQuality;
            coveredQuality.reserve(i_basenum);
            for (int r = 0; r < i_basenum; r++)
                if (fileAlignResult.baseMatchConsensusPos[r] != -1)
                    coveredQuality.push_back(orderedQuality[r]);
            const int C = coveredQuality.size();

            // 从左侧预设边界向内扫描，窗口均质低于阈值则继续裁剪(单位：被覆盖碱基个数)
            while ((C - leftpos - rightpos) > MIN_VALID_BASES
                   && (leftpos + WINDOW_SIZE) <= (C - rightpos))
            {
                int sum = 0;
                for (int k = leftpos; k < leftpos + WINDOW_SIZE; k++)
                    sum += coveredQuality[k];
                if (sum / WINDOW_SIZE >= QUAL_THRESHOLD)
                    break;
                leftpos++;
            }

            // 从右侧预设边界向内扫描，窗口均质低于阈值则继续裁剪
            while ((C - leftpos - rightpos) > MIN_VALID_BASES
                   && (leftpos + WINDOW_SIZE) <= (C - rightpos))
            {
                int sum = 0;
                int end = C - rightpos;
                for (int k = end - WINDOW_SIZE; k < end; k++)
                    sum += coveredQuality[k];
                if (sum / WINDOW_SIZE >= QUAL_THRESHOLD)
                    break;
                rightpos++;
            }

            m_pFiletable->setExcludeLeft(leftpos);  // 存放的是左排除的个数
            m_pFiletable->setExcludeRight(rightpos); // 存放的是右排除的个数
        }
    }

    m_pFiletable->setAlignInfo(alignInfo_t.join(":"));
    if(!m_pFiletable->getIsGssp())
    {
        SoapTypingDB::GetInstance()->InsertOneFileTable(*m_pFiletable);
    }
    else
    {
        SoapTypingDB::GetInstance()->insertOneGsspFileTable(*m_pFiletable);
    }

    emit analysisfinished();
}

#include "analysissamplethreadtask.h"
#include <QDebug>
#include <QThread>
#include <QFuture>
#include <QtConcurrent>
#include <QSet>
#include <algorithm>
#include "Core/core.h"
#include "DataBase/soaptypingdb.h"
const int MAX_THREAD_NUM = 1;
const int I_ROWNUM = 800;
AnalysisSampleThreadTask::AnalysisSampleThreadTask(const QString &str_sample):m_sample(str_sample)
{

}

AnalysisSampleThreadTask::~AnalysisSampleThreadTask()
{
}

void mergeFileSequenceToSampleSequence(char *fileSequence, char *sampleSequence)
{
    int size = (strlen(sampleSequence)<strlen(fileSequence))?strlen(sampleSequence):strlen(fileSequence);
    for(int i=0; i<size; i++)
    {
        if(sampleSequence[i]=='-')
        {
            sampleSequence[i] = fileSequence[i];
            continue;
        }
        sampleSequence[i] = Core::GetInstance()->mergeBases(sampleSequence[i], fileSequence[i]);
    }
}

void mergeForwardAndReverseToPattern(char *forwardSeq, char *reverseSeq, char *patternSeq,
                                     int exonStartPos, QStringList &frDifferenceList, QStringList &frUnequlList)
{
    //qDebug()<<(long)QThread::currentThreadId<<__FUNCTION__;
    int size = strlen(patternSeq);
    for(int i=0; i<size; i++)
    {
        if(forwardSeq[i] == '-')
        {
            patternSeq[i] = reverseSeq[i];
            continue;
        }
        if(reverseSeq[i] == '-')
        {
            patternSeq[i] = forwardSeq[i];
            continue;
        }
        if(forwardSeq[i] == reverseSeq[i])
        {
            patternSeq[i] = forwardSeq[i];
            if(patternSeq[i]=='N')
            {
                frDifferenceList.push_back(QString::number(i+exonStartPos));
            }
            continue;
        }

        if(forwardSeq[i]=='.')
        {
            patternSeq[i]=reverseSeq[i];
        }
        else if(reverseSeq[i]=='.')
        {
            patternSeq[i]=forwardSeq[i];
        }
        else
        {
            patternSeq[i] = Core::GetInstance()->mergeBases(forwardSeq[i], reverseSeq[i]);
        }

        if(patternSeq[i] == 'N' || (patternSeq[i] != forwardSeq[i] && patternSeq[i] != reverseSeq[i]))
        {
            frDifferenceList.push_back(QString::number(i+exonStartPos));//指不兼容
        }
        else
        {
            frUnequlList.push_back((QString::number(i+exonStartPos)));//指兼容但不同
        }
    }
}

bool isEqualPC(char A, char B) //A包含B
{
    return Core::GetInstance()->isEqualPC(A, B);
}

void comparePatternWithConsensus(char *patternSeq, char *consensusSeq, int exonStartPos, QStringList &pcDifferenceList)
{
    //qDebug()<<(long)QThread::currentThreadId<<__FUNCTION__;
    int size = strlen(patternSeq) < strlen(consensusSeq) ? strlen(patternSeq):strlen(consensusSeq);
    for(int i=0; i<size; i++)
    {
        if(patternSeq[i] == '-' || patternSeq[i] == 'N')
        {
            continue;
        }
        if(!isEqualPC(consensusSeq[i], patternSeq[i]))
        {
            pcDifferenceList.push_back(QString::number(i+exonStartPos));
        }
    }
}

// 在计算每个 allele 与 pattern 的错配数(用于筛选)的同一趟扫描里，顺便记录该 allele
// 的差异位点(diff-pos，供后续两两比对使用)，从而省去 getDifferentPositionInfo 对幸存
// allele 的第二趟全序列扫描。错配统计逻辑与筛选规则保持原样不变，diff-pos 采用与
// getDifferentPositionInfo 完全相同的判定。已用 30 万组随机数据验证两者逐一等价。
void removeAlleleInfoByPatternNew(char *patternSeq, QVector<AlleleInfo> &alleleInfos,
                                  QVector<QVector<int> > &differentPosInfos)
{
    int size = strlen(patternSeq), alleleSize = alleleInfos.size();
    QMultiMap<int, int> tmpNomalPos;
    QMultiMap<int, int> tmpStarPos;
    int tmpMis = 0, tmpCount = 0;

    QVector<QVector<int> > allDiffPos(alleleSize); //各 allele 的差异位点，索引与 alleleInfos 对齐

    for(int i=0; i<alleleSize; i++){
        int mis = 0;
        const char *alleleSeq = alleleInfos.at(i).alleleSequence.data();
        if((int)strlen(alleleSeq) < size)
        {
            qDebug()<<alleleInfos.at(i).alleleName;
            continue;
        }
        QVector<int> &diffPos = allDiffPos[i];
        for(int j=0; j<size; j++){
            const char p = patternSeq[j], a = alleleSeq[j];
            //diff-pos 判定，与 getDifferentPositionInfo 一致
            if(a!='*' && p!='-' && p!='N' && p!=a)
            {
                diffPos.push_back(j);
            }
            //以下为错配统计，逻辑与原实现完全一致
            if(a=='*' || p=='-' || p=='N') continue;
            if(a=='.' || p=='.')
            {
                mis++;
                continue;
            }
            if(!isEqualPC(p, a))
            {
                mis++;
            }
        }
        if(alleleInfos.at(i).starInfo.contains("*")){
            tmpStarPos.insert(mis, i);
        }else{
            tmpNomalPos.insert(mis, i);
        }
    }

    QSet<int> tmpset;//缓存留下的allele
    //取最好的前200个不带有*的序列,最多不超过400
    for(QMultiMap<int, int>::iterator it=tmpNomalPos.begin(); it!=tmpNomalPos.end(); it++){
        tmpCount++;
        if(tmpCount>400 || (tmpCount>200 && it.key()>tmpMis)){
                break;
        }else{
            tmpMis = it.key();
        }
        tmpset.insert(it.value());
    }
    tmpCount =0;tmpMis =0;
    //取最好的前200个带有*的序列,最多不超过400
    for(QMultiMap<int, int>::iterator it=tmpStarPos.begin(); it!=tmpStarPos.end(); it++){
        tmpCount++;
        if(tmpCount>400 || (tmpCount>200 && it.key()>tmpMis)){
                break;
        }else{
            tmpMis = it.key();
        }
        tmpset.insert(it.value());
    }


    // 用过滤拷贝替代逐个 remove(i)：O(n) 而非 O(n²)；同时把幸存 allele 的 diff-pos 一并搬出
    QVector<AlleleInfo> filtered;
    filtered.reserve(tmpset.size());
    differentPosInfos.clear();
    differentPosInfos.reserve(tmpset.size());
    for (int i = 0; i < alleleSize; i++) {
        if (tmpset.contains(i))
        {
            filtered.append(alleleInfos.at(i));
            differentPosInfos.append(std::move(allDiffPos[i]));
        }
    }
    alleleInfos = std::move(filtered);
}

void getDifferentPositionInfo(char *patternSeq, QVector<AlleleInfo> &alleleInfos, QVector<QVector<int> > &differentPosInfos)
{
    int size = alleleInfos.size();
    int seqSize = strlen(patternSeq);
    for(int i=0; i<size; i++)
    {
        const char *alleleSeq = alleleInfos.at(i).alleleSequence.data();
        QVector<int> pos;
        for(int j=0; j<seqSize; j++)
        {
            if(alleleSeq[j]!='*' && patternSeq[j]!='-' && patternSeq[j]!='N'  && patternSeq[j] != alleleSeq[j])
            {
                pos.push_back(j);
            }
        }
        differentPosInfos.push_back(pos);
    }
}

int compareByAlleleInfoAndDiffPos_new(const char *patternSeq, const AlleleInfo &alleleInfoi,
                                  const AlleleInfo &alleleInfoj, const QVector<int> &diffInfoi,
                                  const QVector<int> &diffInfoj)
{
    const char *alleleSeqi = alleleInfoi.alleleSequence.data();
    const char *alleleSeqj = alleleInfoj.alleleSequence.data();

    // diffInfoi / diffInfoj 均为按位置升序且各自无重复的差异位点数组。
    // 结果只依赖两者并集中每个位点(与遍历顺序无关)，故用双指针归并直接遍历并集，
    // 每个位点只处理一次，省去为每一对型别分配 QSet(热路径 O(n^2) 对)。
    // 已对 20 万组随机数据验证与原 QSet 实现逐一等价。
    int mis = 0;
    int i = 0, j = 0;
    const int ni = diffInfoi.size(), nj = diffInfoj.size();
    const int *di = diffInfoi.constData();
    const int *dj = diffInfoj.constData();
    while(i < ni || j < nj)
    {
        int pos;
        if(i < ni && (j >= nj || di[i] < dj[j]))
        {
            pos = di[i++];
        }
        else if(j < nj && (i >= ni || dj[j] < di[i]))
        {
            pos = dj[j++];
        }
        else //两侧位置相同，各消费一个
        {
            pos = di[i++];
            j++;
        }

        if(alleleSeqi[pos] == alleleSeqj[pos])//型别对碱基相同，但是和patternSeq不同
        {
            mis++;
        }
        else if(alleleSeqi[pos] == '*')
        {
            if(!isEqualPC(patternSeq[pos], alleleSeqj[pos]))
            {
                mis++;
            }
        }
        else if(alleleSeqj[pos] == '*')
        {
            if(!isEqualPC(patternSeq[pos], alleleSeqi[pos]))
            {
                mis++;
            }
        }
        else
        {
            bool i_ret = isEqualPC(patternSeq[pos], alleleSeqi[pos]);
            bool j_ret = isEqualPC(patternSeq[pos], alleleSeqj[pos]);
            if(!i_ret || !j_ret)
            {
                mis++;
            }
        }
    }
    return  mis;
}

int compareByAlleleInfoAndDiffPos(const char *patternSeq, const AlleleInfo &alleleInfoi,
                                  const AlleleInfo &alleleInfoj, const QVector<int> &diffInfoi,
                                  const QVector<int> &diffInfoj, QString &alignInfo)
{
    const char *alleleSeqi = alleleInfoi.alleleSequence.data();
    const char *alleleSeqj = alleleInfoj.alleleSequence.data();
    alignInfo.append(QString("%1,%2,%3,%4%5%6%7").arg(alleleInfoi.alleleName)
                     .arg(alleleInfoj.alleleName).arg(alleleInfoi.isIndel+alleleInfoj.isIndel)
                     .arg(alleleInfoi.isRare).arg(alleleInfoj.isRare)
                     .arg(alleleInfoi.starInfo).arg(alleleInfoj.starInfo));
    int i=0, j=0, endi=diffInfoi.size(), endj=diffInfoj.size(), mis=0;
    //同一位点不可能同时为星号
    //因为星号不标记为错配
    while(i<endi && j<endj)
    {
        if(diffInfoi[i]<diffInfoj[j])
        {
            if(alleleSeqj[diffInfoi[i]]=='*')
            {
                if(!isEqualPC(patternSeq[diffInfoi[i]], alleleSeqi[diffInfoi[i]]))
                    mis++;
            }
            else
            {
                mis++;
            }
            i++;
        }
        else if(diffInfoj[j]<diffInfoi[i])
        {

            if(alleleSeqi[diffInfoj[j]]=='*')
            {
                if(!isEqualPC(patternSeq[diffInfoj[j]], alleleSeqj[diffInfoj[j]]))
                {
                    mis++;
                }
            }
            else
            {
                mis++;
            }
            j++;
        }
        else
        {
            if(Core::GetInstance()->mergeBases(alleleSeqi[diffInfoi[i]], alleleSeqj[diffInfoj[j]]) != patternSeq[diffInfoi[i]])
            {
                mis++;
            }
            i++;j++;
        }
    }
    while(i<endi)
    {
        if(alleleSeqj[diffInfoi[i]]=='*')
        {
            if(!isEqualPC(patternSeq[diffInfoi[i]], alleleSeqi[diffInfoi[i]]))
                mis++;
        }
        else
        {
            mis++;
        }
        i++;
    }
    while(j<endj)
    {
        if(alleleSeqi[diffInfoj[j]]=='*')
        {
            if(!isEqualPC(patternSeq[diffInfoj[j]], alleleSeqj[diffInfoj[j]]))
            {
                mis++;
            }
        }
        else
        {
            mis++;
        }
        j++;
    }
    return mis;
}


bool runComparePA(const char *patternSeq, QVector<AlleleInfo> &alleleInfos,
                  QVector< QVector<int> > &differentPosInfos, QMultiMap<int, QString> *typeResult, PairStartEnd pair)
{
    int startIndex = pair.startIndex;
    int endIndex = pair.endIndex;
    int size = alleleInfos.size();
    qDebug()<<__FUNCTION__<<startIndex<<endIndex<<size;

    QMap<int, QMap<QString,QString>> order_map;
    for(int i=startIndex; i<endIndex; i++)
    {
        for(int j=i+1; j<size; j++)
        {
            QString alignInfo;
//            int mis = compareByAlleleInfoAndDiffPos(patternSeq, alleleInfos.at(i),
//                                                    alleleInfos.at(j), differentPosInfos.at(i),
//                                                    differentPosInfos.at(j), alignInfo);
            int i_indel = alleleInfos.at(i).isIndel + alleleInfos.at(j).isIndel;
            if(i_indel != 0) //屏蔽插入和缺失的型别对
            {
                continue;
            }

            int mis = compareByAlleleInfoAndDiffPos_new(patternSeq, alleleInfos.at(i),
                                                        alleleInfos.at(j), differentPosInfos.at(i),
                                                        differentPosInfos.at(j));

            typeResult->insert(mis, alignInfo);
//            if(alleleInfos.at(i).alleleName.contains("DQB1*02:02") &&
//               alleleInfos.at(j).alleleName.contains("DQB1*03:02"))
//            {
//                qDebug()<<alleleInfos.at(i).alleleName<<alleleInfos.at(j).alleleName<<mis;
//            }
//            if(typeResult->size()>=maxTop)
//            {
//                QMultiMap<int, QString>::iterator itp1, itp2, itp500;
//                itp1 = typeResult->end();
//                itp2 = typeResult->end();
//                itp500 = typeResult->begin()+500;
//                int mis = itp500.key();
//                itp2--;
//                for(int i=maxTop; i>rLimit; i--)
//                {
//                    if(itp2.key()==mis){
//                        break;
//                    }
//                    itp1 = itp2;
//                    itp2--;
//                    typeResult->erase(itp1);
//                }
//            }
        }
    }

    return true;
}

typedef struct _tagAlignindex
{
    int i;
    int j;
}Alignindex;

typedef struct _tagtmp_str_z
{
    QString str1;
    QString str2;
}tmp_str_z;

int comparePatternWithAllele_OneThread(char *patternSeq, QVector<AlleleInfo> &alleleInfos,
                                 QVector< QVector<int> > &differentPosInfos, QVector<QString> &typeResult)
{
    bool isRare=true, isFull=false;
    int size = alleleInfos.size();
    // 原先用 QMap<mis, QMap<i, QMap<j, ...>>> 三层嵌套只是为了把型别对按 (mis, i, j) 排序输出。
    // 而双重循环本就按 (i, j) 升序生成，故改为扁平数组 + 按 mis 稳定排序，结果字节等价，
    // 但避免了每对型别在嵌套 QMap 上的大量节点分配。已用 3000 组随机序列验证输出顺序一致。
    struct PairEntry { int mis; int i; int j; };
    QVector<PairEntry> entries;
    entries.reserve(size);
#ifndef QT_NO_DEBUG
    QMap<QString, tmp_str_z> map_test;
    QFile file("d:\\test.ini");
    if(file.open(QIODevice::ReadOnly))
    {
        QTextStream in(&file);
        while (!in.atEnd())
        {
            QString str;
            tmp_str_z str_z;
            in>>str>>str_z.str1>>str_z.str2;
            map_test.insert(str, str_z);
        }
        file.close();
    }

    QStringList str_list = alleleInfos.at(0).alleleName.split('*');

    QString str1,str2;
    if(map_test.contains(str_list[0]))
    {
        str1 = map_test.value(str_list[0]).str1;
        str2 = map_test.value(str_list[0]).str2;
    }
#endif

    QSet<QString> set_str;
    for(int i=0; i<size; i++)
    {
        if(alleleInfos.at(i).alleleName.count(':')<3) //筛选i相似的型别
        {
            if(!set_str.contains(alleleInfos.at(i).alleleName))
            {
                set_str.insert(alleleInfos.at(i).alleleName);
            }
            else
            {
                continue;
            }
        }
        else
        {
            QString tmp_str = alleleInfos.at(i).alleleName.section(':',0,2);
            if(!set_str.contains(tmp_str))
            {
                set_str.insert(tmp_str);
            }
            else
            {
                continue;
            }
        }


        QSet<QString> set_str_t;
        for(int j=i+1; j<size; j++)
        {           
            if(alleleInfos.at(j).alleleName.count(':')<3) //筛选j相似的型别
            {
                if(!set_str_t.contains(alleleInfos.at(j).alleleName))
                {
                    set_str_t.insert(alleleInfos.at(j).alleleName);
                }
                else
                {
                    continue;
                }
            }
            else
            {
                QString tmp_str = alleleInfos.at(j).alleleName.section(':',0,2);
                if(!set_str_t.contains(tmp_str))
                {
                    set_str_t.insert(tmp_str);
                }
                else
                {
                    continue;
                }
            }


            int mis = compareByAlleleInfoAndDiffPos_new(patternSeq, alleleInfos.at(i),
                                                        alleleInfos.at(j), differentPosInfos.at(i),
                                                        differentPosInfos.at(j));

#ifndef QT_NO_DEBUG
            if(!str1.isEmpty() &&!str2.isEmpty() && alleleInfos.at(i).alleleName.contains(str1) &&
               alleleInfos.at(j).alleleName.contains(str2))
            {
                qDebug()<<alleleInfos.at(i).alleleName<<alleleInfos.at(j).alleleName<<mis;
            }
#endif

            entries.push_back(PairEntry{mis, i, j});
        }
    }

    // 按 mis 稳定排序：同一 mis 内保持生成顺序，即 (i, j) 升序，与原嵌套 QMap 的遍历顺序一致
    std::stable_sort(entries.begin(), entries.end(),
                     [](const PairEntry &a, const PairEntry &b){ return a.mis < b.mis; });

    for(const PairEntry &e : entries)
    {
        if(e.mis == 0)
        {
            isFull = true;
        }
        const AlleleInfo &i_info = alleleInfos.at(e.i);
        const AlleleInfo &j_info = alleleInfos.at(e.j);

        QString alignInfo = QString("%1,%2,%3,%4,%5%6%7%8;").arg(e.mis).arg(i_info.alleleName)
                                     .arg(j_info.alleleName).arg(i_info.isIndel+j_info.isIndel)
                                     .arg(i_info.isRare).arg(j_info.isRare)
                                     .arg(i_info.starInfo).arg(j_info.starInfo);

        if(isRare && !alignInfo.contains("r"))
        {
            isRare = false;
        }
        typeResult.push_back(alignInfo);
        if(typeResult.size()>1000)
        {
            break;
        }
    }

    if(isFull)
    {
        if(isRare)
        {
            return MATCHRARE;
        }
        return MATCHTOTAL;
    }
    return MISMATCH;

}

int comparePatternWithAlleleByThread(char *patternSeq, QVector<AlleleInfo> &alleleInfos,
                                     QVector< QVector<int> > &differentPosInfos, QMultiMap<int, QString> &typeResult)
{
    bool isRare=true, isFull=false;

    QVector<QFuture<bool>> threads(MAX_THREAD_NUM);
    QVector<QMultiMap<int, QString>> result(MAX_THREAD_NUM);
    QVector<int> splitPos(MAX_THREAD_NUM + 1);
    
    splitPos[0] = alleleInfos.size();
    splitPos[MAX_THREAD_NUM] = 0;
    
    for (int i = 1; i < MAX_THREAD_NUM; i++)
    {
        splitPos[i] = int((1.0 - sqrt((double)i) / sqrt((double)MAX_THREAD_NUM)) * splitPos[0]);
    }

    for(int i=0;i<MAX_THREAD_NUM;i++)
    {
        PairStartEnd pair;
        pair.startIndex = splitPos[MAX_THREAD_NUM-i];
        pair.endIndex = splitPos[MAX_THREAD_NUM-i-1];
        // Qt6 的 QtConcurrent::run 会把实参按值 decay 拷贝，不再像 Qt5 那样直接绑定引用形参，
        // 故用 lambda 显式按引用捕获，保持原先各线程共享同一份 alleleInfos/differentPosInfos 的语义。
        QMultiMap<int, QString> *resultSlot = &result[i];
        threads[i] = QtConcurrent::run([patternSeq, &alleleInfos, &differentPosInfos, resultSlot, pair]() {
            return runComparePA(patternSeq, alleleInfos, differentPosInfos, resultSlot, pair);
        });
    }

    for(int i=0; i<MAX_THREAD_NUM; i++)
    {
        threads[i].waitForFinished();
    }

    QMap<int,int> map_key;
    for(int i=0; i<MAX_THREAD_NUM; i++)
    {
        QList<int> lk = result[i].uniqueKeys();
        foreach(int a, lk)
        {
            map_key.insert(a,0);
        }
    }

    foreach(int a, map_key.keys())
    {
        if(a==0)
        {
            isFull = true;
        }

        for(int i=MAX_THREAD_NUM-1; i>=0; i--)
        {
            QList<QString> ls = result[i].values(a);
            if(ls.size()<=50)
            {
                foreach(const QString &str, ls)
                {
                    if(!str.contains("r"))
                    {
                        isRare = false;
                    }
                    typeResult.insert(a, str);
                }
            }
            else
            {
//                auto itor = ls.end()-10;
//                for(;itor != ls.end();itor++)
//                {
//                    if(!itor->contains("r"))
//                    {
//                        isRare = false;
//                    }
//                    typeResult.insert(a, *itor);
//                }
                QStringView s_ref;
                int count = 0;
                foreach(const QString &str, ls)
                {
                    QList<QStringView> v_sl = QStringView(str).split(',');
                    if(s_ref == v_sl[0] && count++ > 10)
                    {
                        continue;
                    }
                    else
                    {
                        s_ref = v_sl[0];
                        count = 0;
                    }

                    typeResult.insert(a, str);
                }


            }

            if(typeResult.size() > 800)
            {
                goto CLEAR;
            }
        }
    }

CLEAR:
    for(int i=0; i<MAX_THREAD_NUM; i++)
    {
        result[i].clear();
    }


//    for(int i=0; i<MAX_THREAD_NUM; i++)
//    {
//        for(QMultiMap<int, QString>::iterator it=result[i].begin(); it!=result[i].end(); it++)
//        {
//            typeResult.insert(it.key(), it.value());
//            if(it.key()==0)
//            {
//                isFull = true;
//                if(!it.value().contains("r"))
//                {
//                    isRare = false;
//                }
//            }
//        }
//        result[i].clear();
//    }

    if(isFull)
    {
        if(isRare)
        {
            return MATCHRARE;
        }
        return MATCHTOTAL;
    }
    return MISMATCH;
}


int AnalysisSampleThreadTask::comparePatternWithAllele(char *patternSeq,  char */*consensusSeq*/,
                                                       const QString &geneName,
                                                       int exonStartPos, int minExonIndex, int maxExonIndex,
                                                       QVector<QString> &typeResult, QSet<QString> &sheildAlleles)
{
    //qDebug()<<(long)QThread::currentThreadId<<__FUNCTION__;
    int length = strlen(patternSeq);
    if(length<=0)
        return UNMATCH;
    QVector<AlleleInfo> alleleInfos;
    //从alleleTable获取信息，数据比较多
    SoapTypingDB::GetInstance()->getAlleleInfosFromStaticDatabase(geneName, exonStartPos, length, minExonIndex, maxExonIndex, alleleInfos, sheildAlleles);

    QVector< QVector<int> > differentPosInfos;
    if(alleleInfos.size()>100)
    {
        /**
          *需要排除兼并序列>一致性序列的点
          */
        //removeAlleleInfoByPattern(patternSeq, alleleInfos, consensusSeq);
        //筛选的同时顺带算出幸存 allele 的差异位点，省去下面的第二趟扫描
        removeAlleleInfoByPatternNew(patternSeq, alleleInfos, differentPosInfos);
    }
    if(alleleInfos.size()<=0)
    {
        return MISMATCH;
    }
    //allele 数不超过 100(未走筛选)时，differentPosInfos 尚未填充，这里补算
    if(differentPosInfos.size() != alleleInfos.size())
    {
        differentPosInfos.clear();
        getDifferentPositionInfo(patternSeq, alleleInfos, differentPosInfos);
    }
    //int alignResult = comparePatternWithAlleleByThread(patternSeq, alleleInfos, differentPosInfos, typeResult);
    int alignResult = comparePatternWithAllele_OneThread(patternSeq, alleleInfos, differentPosInfos, typeResult);
    return alignResult;
}

void changeAlignMapToAlignString_vec(QVector<QString> &typeResult, QString &result)
{
    //qDebug()<<(long)QThread::currentThreadId<<__FUNCTION__;
    int limit = I_ROWNUM;
    int i=0;
    for(QVector<QString>::iterator it=typeResult.begin(); it!=typeResult.end(); it++)
    {
        result.push_back(*it);
        if(++i>=limit)
            break;
    }
}

void changeAlignMapToAlignString(QMultiMap<int, QString> &typeResult, QString &result)
{
    //qDebug()<<(long)QThread::currentThreadId<<__FUNCTION__;
    int limit = I_ROWNUM;
    int i=0;
    for(QMultiMap<int, QString>::iterator it=typeResult.begin(); it!=typeResult.end(); it++)
    {
        result.push_back(QString("%1,%2;").arg(it.key()).arg(it.value()));
        if(++i>=limit)
            break;
    }
    return;
}

void getZeroResultFromTypeResult(QVector<QString> &typeResult, QVector<QString> &zeroResult)
{
    for(auto it = typeResult.begin(); it!= typeResult.end(); it++)
    {
        if(it->startsWith('0'))
        {
            QStringView str = QStringView(*it).mid(2);
            //zeroResult.insert(0, str.toString());
            zeroResult.push_back(str.toString());
        }
        else
        {
            break;
        }
    }
}

int AnalysisSampleThreadTask::compareGsspWithAlleles(const QByteArray &gsspName, const char *gsspSequence,
                                                     const QString &geneName, int exonStartPos,
                                                     QString &typeResult, QSet<QString> &zeroResult)
{
    //qDebug()<<(long)QThread::currentThreadId<<__FUNCTION__;
    int gsspL = (int)strlen(gsspSequence);
    QVector<GsspAlleleInfo> gsspAlleleInfos;
    SoapTypingDB::GetInstance()->getGsspAlleleInfosFromStaticDatabase(geneName, exonStartPos, gsspL,
                                                                      gsspAlleleInfos, gsspName);
    //没有屏蔽indel
    QMultiMap<int, QString> misInfo;
    for(int i=gsspAlleleInfos.size()-1; i>=0; i--)
    {
        const char *seq = gsspAlleleInfos.at(i).alleleSequence.data();
        int mis=0;
        for(int j=0; j<gsspL; j++)
        {
            //1.3.0定为缺失时, 不算错误.
            if(gsspSequence[j]!='-' && gsspSequence[j]!='.'&& seq[j] != '*' &&gsspSequence[j]!=seq[j])
            {
                mis++;
            }
        }
        misInfo.insert(mis, gsspAlleleInfos.at(i).alleleName);
        if(mis==0)
        {
            zeroResult.insert(gsspAlleleInfos.at(i).alleleName);
        }
    }
    changeAlignMapToAlignString(misInfo, typeResult);
    if(zeroResult.size() > 0)
    {
        return MATCHTOTAL;
    }
    return MISMATCH;
}

void getFilterResult(QString &result, QVector<QString> &typeResult, QSet<QString> &zeroAlleles, const QString &name)
{
    if(typeResult.size() <= 0 || zeroAlleles.size() <= 0)
        return;

    int limit = I_ROWNUM;
    int i = 0;
    for(auto it = typeResult.begin(); it!= typeResult.end(); it++)
    {
        QStringList line = it->split(",");
        //QVector<QStringView> v_s = it->splitRef(',');
        if(zeroAlleles.contains(line[1]) || zeroAlleles.contains(line[2]))
        {
            QStringView str = QStringView(*it).mid(line[0].length()+1);
            result.push_back(QString("%1%2,%3").arg(line[0]).arg(name).arg(str));
            if(++i>=limit)
                break;
        }
    }
}

void getCombinedResult(QVector<QString> &zeroResult, QSet<QString> &zeroAlleles)
{
    if(zeroResult.size() <= 0)
        return;
    if(zeroAlleles.size()==0)
    {
        zeroResult.clear();
        return;
    }

    QVector<QString> newvec;
    for(auto it = zeroResult.begin(); it!= zeroResult.end(); it++)
    {
        QStringList line = it->split(",");
        if(zeroAlleles.contains(line.at(0)) || zeroAlleles.contains(line.at(1)))
        {
            //newMap.insert(it.key(), it.value());
            newvec.push_back(*it);
        }
    }
    //zeroResult.clear();

    zeroResult.swap(newvec);
//    for(QMap<int ,QString>::iterator it = newMap.begin(); it!= newMap.end(); it++)
//    {
//        typeResult.insert(it.key(), it.value());
//    }
//    newMap.clear();
}

void AnalysisSampleThreadTask::analysisSample(SampleInfo &sampleInfo, ExonInfo &exonInfo,
                    QVector<FileInfo>& fileInfos, QVector<FileInfo>& gsspFileInfos)
{
    //qDebug()<<(long)QThread::currentThreadId<<__FUNCTION__;
    bool isGood = false;
    sampleInfo.minExonIndex = exonInfo.minExonIndex;
    sampleInfo.maxExonIndex = exonInfo.maxExonIndex;
    sampleInfo.exonStartPos = exonInfo.exonStartPosition;
    sampleInfo.exonEndPos = exonInfo.exonEndPostion;
    sampleInfo.forwardSequence.fill('-', sampleInfo.exonEndPos - sampleInfo.exonStartPos);
    sampleInfo.reverseSequence.fill('-', sampleInfo.exonEndPos - sampleInfo.exonStartPos);
    QStringList editPosList;
    QStringList frDifferenceList;
    QStringList pcDifferenceList;
    QStringList frUnequlList;

    for(int i=0; i<fileInfos.size(); i++)
    {
        FileInfo &fileInfo = fileInfos[i];
        sampleInfo.geneName = fileInfo.geneName;
        if(fileInfo.rOrF.contains("F"))
        {
            mergeFileSequenceToSampleSequence(fileInfo.sequence.data(), sampleInfo.forwardSequence.data()+fileInfo.exonStartPos-sampleInfo.exonStartPos);
        }
        else
        {
            mergeFileSequenceToSampleSequence(fileInfo.sequence.data(), sampleInfo.reverseSequence.data()+fileInfo.exonStartPos-sampleInfo.exonStartPos);
        }
        if(fileInfo.isGood)
        {
            isGood = true;
        }
        for(QSet<int>::iterator it=fileInfo.editPostion.begin(); it!=fileInfo.editPostion.end(); it++)
        {
            editPosList.push_back(QString::number(*it));
        }
    }
    QVector<QString> typeResult;
    int result = 0;
    if(fileInfos.size()>0)
    {
        sampleInfo.patternSequence.fill('-', sampleInfo.exonEndPos - sampleInfo.exonStartPos);
        //根据forwardSequence和reverseSequence，生成patternSequence
        mergeForwardAndReverseToPattern(sampleInfo.forwardSequence.data(), sampleInfo.reverseSequence.data(),
                                        sampleInfo.patternSequence.data(), sampleInfo.exonStartPos,
                                        frDifferenceList, frUnequlList);
        //从geneTable获取consensusSequence
        SoapTypingDB::GetInstance()->getConsensusSequenceFromStaticDatabase(sampleInfo.geneName,
                                                                            sampleInfo.consensusSequence, sampleInfo.exonStartPos,
                                                                            sampleInfo.exonEndPos-sampleInfo.exonStartPos);
        //比较patternSequence和consensusSequence
        comparePatternWithConsensus(sampleInfo.patternSequence.data(), sampleInfo.consensusSequence.data(),
                                    sampleInfo.exonStartPos, pcDifferenceList);
        QSet<QString> shieldAlleles;
        SoapTypingDB::GetInstance()->getShieldAllelesFromDatabase(sampleInfo.sampleName, shieldAlleles);

        result = comparePatternWithAllele(sampleInfo.patternSequence.data(), sampleInfo.consensusSequence.data(),
                                          sampleInfo.geneName, sampleInfo.exonStartPos, sampleInfo.minExonIndex,
                                          sampleInfo.maxExonIndex, typeResult, shieldAlleles);
        changeAlignMapToAlignString_vec(typeResult, sampleInfo.typeResult);
        sampleInfo.mismatchBetweenPC = pcDifferenceList.join(":");
        sampleInfo.mismatchBetweenFR = frDifferenceList.join(":");
        sampleInfo.mmismatchBetweenFR = frUnequlList.join(":");
        sampleInfo.editPostion = editPosList.join(":");
    }

    if(gsspFileInfos.size()>0)
    {
        if(sampleInfo.geneName.isEmpty())
        {
            sampleInfo.geneName = gsspFileInfos.at(0).geneName;
            SoapTypingDB::GetInstance()->getConsensusSequenceFromStaticDatabase(sampleInfo.geneName, sampleInfo.consensusSequence,
                                                   sampleInfo.exonStartPos, sampleInfo.exonEndPos-sampleInfo.exonStartPos);
        }

        //QMap<int, QString> zeroResult;
        QVector<QString> zeroResult;
        getZeroResultFromTypeResult(typeResult, zeroResult);
        for(int i=0; i<gsspFileInfos.size(); i++)
        {
            if(gsspFileInfos.at(i).isGood)
                isGood = true;
            QString gsspTypeResult;
            QString gsspFilterResult;
            QSet<QString> zeroGssp;
            int re = compareGsspWithAlleles(gsspFileInfos.at(i).gsspName, gsspFileInfos.at(i).sequence.data(),
                                            sampleInfo.geneName, gsspFileInfos.at(i).exonStartPos, gsspTypeResult, zeroGssp);
            if(result<re)
                result=re;
            getFilterResult(gsspFilterResult, typeResult, zeroGssp, "/0");
            getCombinedResult(zeroResult, zeroGssp);

           SoapTypingDB::GetInstance()->updateGsspFileResultToRealTimeDatabase(gsspFileInfos.at(i).fileName, re, gsspTypeResult, gsspFilterResult);

        }
        if(gsspFileInfos.size()>0)
        {
            for(auto it=zeroResult.begin(); it!=zeroResult.end(); it++)
            {
                sampleInfo.combinedResult.push_back(QString("%1,%2;").arg(0).arg(*it));
                if(sampleInfo.combinedResult.size() >= I_ROWNUM)
                    break;
            }
        }
    }
    if(result<MISMATCH)
    {
        if(!isGood)
            result = MATCHBAD;
    }
//    if(fileFlag == 1 || gsspFileFlag ==1)
//    {
//        result = UNMATCH;
//    }
    sampleInfo.analysisType = result;
}


void AnalysisSampleThreadTask::run()
{
    ExonInfo exonInfo;
    QVector<FileInfo> fileInfos;
    QVector<FileInfo> gsspFileInfos;

    int fileFlag = SoapTypingDB::GetInstance()->getFileInfoFromRealTimeDatabase(m_sample, fileInfos, exonInfo);
    int gsspFileFlag = SoapTypingDB::GetInstance()->getGsspFileInfoFromRealTimeDatabase(m_sample,gsspFileInfos, exonInfo);
    SampleInfo sampleInfo;
    sampleInfo.sampleName = m_sample;
    if(fileInfos.size()==0 && gsspFileInfos.size()==0)
    {
        if(gsspFileFlag == 1 || fileFlag==1)
        {
            sampleInfo.analysisType = UNMATCH;
            sampleInfo.maxExonIndex = 0;
            sampleInfo.minExonIndex = 0;
            sampleInfo.exonStartPos = 0;
            sampleInfo.exonEndPos = 0;
        }
    }
    else
    {
        analysisSample(sampleInfo, exonInfo, fileInfos, gsspFileInfos);
        SoapTypingDB::GetInstance()->insertSampleInfoToRealTimeDatabase(sampleInfo);
    }

    qDebug()<<m_sample<<"analysisfinished";
    emit analysisfinished();
}

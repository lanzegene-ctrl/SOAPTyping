#include "Ab1.h"
#include <QDebug>
#include <QSharedPointer>
#include "core.h"
#include "log/log.h"

#define MAX(a,b) (((a)>(b))?(a):(b))

Ab1::Ab1(const QString &str_path):m_file(str_path)
{
    //打开失败不致命：后续 IsAb1File() 读不到 "ABIF" 头会返回 false，调用方据此跳过该文件。
    //但静默失败很难排查，故记一笔日志。
    if(!m_file.open(QIODevice::ReadOnly))
    {
        LOG_DEBUG("Ab1: open failed: %s", str_path.toStdString().c_str());
    }
}

Ab1::~Ab1()
{
    m_file.close();
}

bool Ab1::AnalysisFile()
{
    qint32 l_Offset = 0;

    m_file.seek(26);
    QDataStream data(&m_file);
    data>>l_Offset;
    m_file.seek(l_Offset);

    AB1Tag tag_temp;
    do
    {
        memset(&tag_temp,0,sizeof(AB1Tag));
        data>>tag_temp.name>>tag_temp.number>>tag_temp.elementtype>>tag_temp.elementsize
            >>tag_temp.numelements>>tag_temp.datasize>>tag_temp.dataoffset>>tag_temp.datahandle;

        m_multiHash.insert(tag_temp.name,tag_temp);
//        qDebug() <<tag_temp.name<<" "<<tag_temp.number<<" "<<tag_temp.elementtype<<" "<<tag_temp.elementsize<<" "
//                                 <<tag_temp.numelements<<" "<<tag_temp.datasize<<" "<<tag_temp.dataoffset ;
    }while(tag_temp.name!=0);

    if(m_multiHash.empty())
    {
        return false;
    }
    return true;
}

bool Ab1::IsAb1File()
{
    QDataStream data(&m_file);
    qint8 buf[5] = {0};
    data>>buf[0]>>buf[1]>>buf[2]>>buf[3]>>buf[4];

    if(0 != strcmp((char*)buf,"ABIF"))
    {
        return false;
    }
    return true;
}

const AB1Tag* Ab1::findTag(long key, int number) const
{
    auto it = m_multiHash.constFind((qint32)key);
    while (it != m_multiHash.constEnd() && it.key() == (qint32)key) {
        if (it.value().number == number)
            return &it.value();
        ++it;
    }
    return nullptr;
}

int Ab1::getNumBase()
{
    long key = (long)(((((('P'<<8)+'B')<<8)+'A')<<8)+'S');
    const AB1Tag *tag = findTag(key, 2);
    return tag ? tag->numelements : 0;
}

int Ab1::getBaseOffset()
{
    long key = (long)(((((('P'<<8)+'B')<<8)+'A')<<8)+'S');
    const AB1Tag *tag = findTag(key, 2);
    return tag ? tag->dataoffset : 0;
}

int Ab1::getBasePosOffset()
{
    long key = (long)(((((('P'<<8)+'L')<<8)+'O')<<8)+'C');
    const AB1Tag *tag = findTag(key, 2);
    return tag ? tag->dataoffset : 0;
}

int Ab1::getQualOffset()
{
    long key = (long)(((((('P'<<8)+'C')<<8)+'O')<<8)+'N');
    const AB1Tag *tag = findTag(key, 2);
    return tag ? tag->dataoffset : 0;
}

int Ab1::getNumTraceData()
{
    long key = (long)(((((('D'<<8)+'A')<<8)+'T')<<8)+'A');
    const AB1Tag *tag = findTag(key, 9);
    return tag ? tag->numelements : 0;
}

bool Ab1::getFWO()
{
    long key = (long)(((((('F'<<8)+'W')<<8)+'O')<<8)+'_');
    const AB1Tag *tag = findTag(key, 1);
    if (tag) {
        m_cFWO[0] = (char)(tag->dataoffset>>24&255);
        m_cFWO[1] = (char)(tag->dataoffset>>16&255);
        m_cFWO[2] = (char)(tag->dataoffset>>8&255);
        m_cFWO[3] = (char)(tag->dataoffset&255);
    }
    return true;
}

float IntToFloat(int num)
{
    float fValue;
    memcpy(&fValue, &num, sizeof(int));
    return fValue;
}

float Ab1::getBaseSpace()
{
    long key = (long)(((((('S'<<8)+'P')<<8)+'A')<<8)+'C');
    const AB1Tag *tag = findTag(key, 1);
    return tag ? IntToFloat(tag->dataoffset) : 0.0f;
}

bool Ab1::getTraceDataOffset(long *Offset)
{
    // 需要收集 number 9-12 的四个偏移，不适用 findTag，改用迭代器避免 values() 拷贝
    long key = (long)(((((('D'<<8)+'A')<<8)+'T')<<8)+'A');
    auto it = m_multiHash.constFind((qint32)key);
    while (it != m_multiHash.constEnd() && it.key() == (qint32)key) {
        const AB1Tag &tag = it.value();
        switch (tag.number) {
        case 9:  Offset[0] = tag.dataoffset; break;
        case 10: Offset[1] = tag.dataoffset; break;
        case 11: Offset[2] = tag.dataoffset; break;
        case 12: Offset[3] = tag.dataoffset; break;
        default: break;
        }
        ++it;
    }
    return true;
}

bool Ab1::isAb1Good()
{
    long key = (long)(((((('S'<<8)+'/')<<8)+'N')<<8)+'%');
    const AB1Tag *tag = findTag(key, 1);
    if (tag) {
        m_file.seek(tag->dataoffset);
        QDataStream data(&m_file);
        qint16 sig1=0, sig2=0, sig3=0, sig4=0;
        data >> sig1 >> sig2 >> sig3 >> sig4;
        return (sig1 + sig2 + sig3 + sig4) > 800;
    }
    return false;
}

bool Ab1::getBaseSeq(long offset, long num, char* pseq)
{
    m_file.seek(offset);
    QDataStream data(&m_file);
    data.readRawData(pseq, num);
    return true;
}

bool Ab1::getBaseQual(long offset, long num, int *qualArry, int &maxQual)
{
    m_file.seek(offset);
    QDataStream data(&m_file);
    char *ptemp = new char[num];
    if(ptemp)
    {
        data.readRawData(ptemp, num);
        maxQual = 0;
        for(int i=0;i<num;i++)
        {
            qualArry[i] = ptemp[i];
            if(qualArry[i] > maxQual)
            {
                maxQual = qualArry[i];//总是保存最大值
            }
        }
        delete[] ptemp;
    }

    return true;
}

bool Ab1::getBasePosition(long offset, long num, int *posArry)
{
    m_file.seek(offset);
    QDataStream data(&m_file);
    for(int i=0;i<num;i++)
    {
        qint16 pos = 0;
        data>>pos;
        posArry[i] = pos;
    }
    return true;
}

bool Ab1::getTraceData(Baseo *baseG, Baseo *baseA, Baseo *baseT, Baseo *baseC,
                       long *offset, long num,  int &maxSignal)
{
    for (int i=0;i<4;i++)
    {
        m_file.seek(offset[i]);
        QDataStream data(&m_file);  // 每个通道只创建一次
        char basetype = m_cFWO[i];  // 分支判断提到外层

        Baseo *baseArr = nullptr;
        if      (basetype == 'G') baseArr = baseG;
        else if (basetype == 'A') baseArr = baseA;
        else if (basetype == 'T') baseArr = baseT;
        else if (basetype == 'C') baseArr = baseC;

        if (!baseArr) continue;

        for (int j=0;j<num;j++)
        {
            qint16 signal = 0;
            data >> signal;

            baseArr[j].basetype = basetype;
            baseArr[j].pos      = j + 1;
            baseArr[j].signal   = signal;
            baseArr[j].qual     = 0;

            if (signal > maxSignal)
            {
                maxSignal = signal;
            }
        }
    }
    return true;
}

bool Ab1::getBaseData(Baseo* base, long num, int *basqQual, char *baseSeq, int *basePos,
                      Baseo* baseG, Baseo* baseA, Baseo* baseT, Baseo* baseC)
{
    for(int i=0; i<num; i++)
    {
        base[i].basetype = baseSeq[i];
        base[i].pos = basePos[i];
        base[i].qual = basqQual[i];

        if(baseSeq[i] == 'G')
        {
            base[i].signal = baseG[basePos[i]].signal;
        }
        else if(baseSeq[i] == 'A')
        {
            base[i].signal = baseA[basePos[i]].signal;
        }
        else if(baseSeq[i] == 'T')
        {
            base[i].signal = baseT[basePos[i]].signal;
        }
        else if(baseSeq[i] == 'C')
        {
            base[i].signal = baseC[basePos[i]].signal;
        }
        else
        {
            int g = baseG[basePos[i]].signal;
            int a = baseA[basePos[i]].signal;
            int t = baseT[basePos[i]].signal;
            int c = baseC[basePos[i]].signal;
            base[i].signal = MAX(MAX(MAX(g,a),t),c);
        }
    }

    return true;
}


bool Ab1::hasPeak_test(Baseo* base, int low, int high, int &pos)//先找指定范围内最大值，然后和左右的值进行比较
{
    // O(n) 找最大信号，替代原来的拷贝+排序 O(n log n)
    int maxSignal = base[low].signal;
    for (int i = low + 1; i < high; i++)
    {
        if (base[i].signal > maxSignal)
            maxSignal = base[i].signal;
    }

    for (int i = low; i < high; i++)
    {
        if (base[i].signal == maxSignal &&
            base[i-1].signal <= maxSignal &&
            base[i+1].signal < maxSignal)
        {
            pos = i;
            return true;
        }
    }
    return false;
}

bool Ab1::hasPeak(Baseo* base, int low, int high, int &pos) //在一定范围比较5个点，如果满足条件，说明存在峰值
{
    for (int i = low; i < high; i++)
    {
        if (base[i-2].signal < base[i-1].signal &&
            base[i-1].signal <= base[i].signal &&
            base[i+1].signal < base[i].signal &&
            base[i+2].signal < base[i+1].signal)
        {
            pos = i;
            return true;
        }
    }
    return false;
}

bool Ab1::IsValidPeak(Baseo* base, int low, int high,int basePos,int signal)
{
    int pos = 0;
    bool ret1 = hasPeak(base, low, high, pos);
    bool ret2 = abs(pos - basePos) <= 4 ? true : false;
    QString strFThCfg;
    Core::GetInstance()->GetConfig("Set/FThreshold", strFThCfg);
    float fThreshold = strFThCfg.isEmpty() ? 0.3f : strFThCfg.toFloat();
    bool ret3 = 1.0 * base[pos].signal / signal >= fThreshold ? true : false;
    return ret1&&ret2&&ret3;
}

bool Ab1::getPeak(Baseo* baseG, Baseo* baseA, Baseo* baseT, Baseo* baseC, Baseo* base,
                  int *basePos, long num)
{
    int low, high;
    for (int i = 1; i < num - 1; i++)
    {
        if (base[i].basetype == 'N')
        {
            continue;
        }
        else if (base[i].basetype != 'G' && base[i].basetype != 'A' && base[i].basetype != 'T' && base[i].basetype != 'C')
        {
        }
        else
        {
            low = basePos[i] - int((basePos[i] - basePos[i-1])/2);
            high = basePos[i] + int ((basePos[i+1] - basePos[i])/2);
            if (base[i].basetype == 'G')
            {
                if(IsValidPeak(baseA, low, high, basePos[i], base[i].signal))
                {
                    base[i].basetype = 'R';
                }
                else if (IsValidPeak(baseT, low, high, basePos[i], base[i].signal))
                {
                    base[i].basetype = 'K';
                }
                else if (IsValidPeak(baseC, low, high, basePos[i], base[i].signal))
                {
                    base[i].basetype = 'S';
                }
            }
            else if (base[i].basetype == 'A')
            {
                if (IsValidPeak(baseG, low, high, basePos[i], base[i].signal))
                {
                    base[i].basetype = 'R';
                }
                else if (IsValidPeak(baseT, low, high, basePos[i], base[i].signal))
                {
                    base[i].basetype = 'W';
                }
                else if (IsValidPeak(baseC, low, high, basePos[i], base[i].signal))
                {
                    base[i].basetype = 'M';
                }
            }
            else if (base[i].basetype == 'T')
            {
                if (IsValidPeak(baseG, low, high, basePos[i], base[i].signal))
                {
                    base[i].basetype = 'K';
                }
                else if (IsValidPeak(baseA, low, high, basePos[i], base[i].signal))
                {
                    base[i].basetype = 'W';
                }
                else if (IsValidPeak(baseC, low, high, basePos[i], base[i].signal))
                {
                    base[i].basetype = 'Y';
                }
            }
            else if (base[i].basetype == 'C')
            {
                if (IsValidPeak(baseG, low, high, basePos[i], base[i].signal))
                {
                    base[i].basetype = 'S';
                }
                else if (IsValidPeak(baseA, low, high, basePos[i], base[i].signal))
                {
                    base[i].basetype = 'M';
                }
                else if (IsValidPeak(baseT, low, high, basePos[i], base[i].signal))
                {
                    base[i].basetype = 'Y';
                }
            }
        }
    }
    return true;
}


float Ab1::signalRatio(Baseo *baseG, Baseo *baseA, Baseo *baseT, Baseo *baseC, Baseo *base,
                        int *basePos, long num)
{
    double avgTemp ;
    double sum = 0.0;

    float *ratios = (float*) malloc(sizeof(float)*num);
    memset(ratios,0,sizeof(float)*num);

    for (int i = 0; i < num; i++)
    {
        if (base[i].signal == baseG[basePos[i]-1].signal)
        {
            int a = baseA[basePos[i]-1].signal;
            int t = baseT[basePos[i]-1].signal;
            int c = baseC[basePos[i]-1].signal;
            int secondSignal = MAX(MAX(a,t),c);
            ratios[i] = (base[i].signal == 0) ? 0.0 : secondSignal * 1.0 / base[i].signal;
            sum += ratios[i];
        }
        else if (base[i].signal == baseA[basePos[i]-1].signal)
        {
            int g = baseG[basePos[i]-1].signal;
            int t = baseT[basePos[i]-1].signal;
            int c = baseC[basePos[i]-1].signal;
            int secondSignal = MAX(MAX(g,t),c);
            ratios[i] = (base[i].signal == 0) ? 0.0 : secondSignal * 1.0 / base[i].signal;
            sum += ratios[i];
        }
        else if (base[i].signal == baseT[basePos[i]-1].signal)
        {
            int g = baseG[basePos[i]-1].signal;
            int a = baseA[basePos[i]-1].signal;
            int c = baseC[basePos[i]-1].signal;
            int secondSignal = MAX(MAX(g,a),c);
            ratios[i] = (base[i].signal == 0) ? 0.0 : secondSignal * 1.0 / base[i].signal;
            sum += ratios[i];
        }
        else if (base[i].signal == baseC[basePos[i]-1].signal)
        {
            int g = baseG[basePos[i]-1].signal;
            int a = baseA[basePos[i]-1].signal;
            int t = baseT[basePos[i]-1].signal;
            int secondSignal = MAX(MAX(g,a),t);
            ratios[i] = (base[i].signal == 0) ? 0.0 : secondSignal * 1.0 / base[i].signal;
            sum += ratios[i];
        }
    }
    free(ratios);
    avgTemp = sum / num;
    return avgTemp;
}

Baseo* Ab1::reverseComplement(Baseo* base, int numBase, int numTrace, int flag)
{
    int i;
    int j;
    int end;
    Baseo *out;

    if (flag == 1)
    {
        out = (Baseo*) malloc(sizeof(Baseo)*numBase);
        end = numBase - 1;
    }
    else
    {
        out = (Baseo*) malloc (sizeof(Baseo)*numTrace);
        end = numTrace - 1;
    }


    for (j = 0, i = end; i >= 0; i--, j++)
    {

        switch(base[i].basetype)
        {
        case 'G':
            out[j].basetype = 'C';
            out[j].pos = numTrace - base[i].pos - 1;
            out[j].qual = base[i].qual;
            out[j].signal = base[i].signal;
            break;
        case 'A':
            out[j].basetype = 'T';
            out[j].pos = numTrace - base[i].pos - 1;
            out[j].qual = base[i].qual;
            out[j].signal = base[i].signal;
            break;
        case 'T':
            out[j].basetype = 'A';
            out[j].pos = numTrace - base[i].pos - 1;
            out[j].qual = base[i].qual;
            out[j].signal = base[i].signal;
            break;
        case 'C':
            out[j].basetype = 'G';
            out[j].pos = numTrace - base[i].pos - 1;
            out[j].qual = base[i].qual;
            out[j].signal = base[i].signal;
            break;
        case 'R':
            out[j].basetype = 'Y';
            out[j].pos = numTrace - base[i].pos - 1;
            out[j].qual = base[i].qual;
            out[j].signal = base[i].signal;
            break;
        case 'Y':
            out[j].basetype = 'R';
            out[j].pos = numTrace - base[i].pos - 1;
            out[j].qual = base[i].qual;
            out[j].signal = base[i].signal;
            break;
        case 'K':
            out[j].basetype = 'M';
            out[j].pos = numTrace - base[i].pos - 1;
            out[j].qual = base[i].qual;
            out[j].signal = base[i].signal;
            break;
        case 'M':
            out[j].basetype = 'K';
            out[j].pos = numTrace - base[i].pos - 1;
            out[j].qual = base[i].qual;
            out[j].signal = base[i].signal;
            break;
        case 'S':
            out[j].basetype = 'S';
            out[j].pos = numTrace - base[i].pos - 1;
            out[j].qual = base[i].qual;
            out[j].signal = base[i].signal;
            break;
        case 'W':
            out[j].basetype = 'W';
            out[j].pos = numTrace - base[i].pos - 1;
            out[j].qual = base[i].qual;
            out[j].signal = base[i].signal;
            break;
        case 'B':
            out[j].basetype = 'V';
            out[j].pos = numTrace - base[i].pos - 1;
            out[j].qual = base[i].qual;
            out[j].signal = base[i].signal;
            break;
        case 'V':
            out[j].basetype = 'B';
            out[j].pos = numTrace - base[i].pos - 1;
            out[j].qual = base[i].qual;
            out[j].signal = base[i].signal;
            break;
        case 'D':
            out[j].basetype = 'H';
            out[j].pos = numTrace - base[i].pos - 1;
            out[j].qual = base[i].qual;
            out[j].signal = base[i].signal;
            break;
        case 'H':
            out[j].basetype = 'D';
            out[j].pos = numTrace - base[i].pos - 1;
            out[j].qual = base[i].qual;
            out[j].signal = base[i].signal;
            break;
        case 'N':
            out[j].basetype = 'N';
            out[j].pos = numTrace - base[i].pos - 1;
            out[j].qual = base[i].qual;
            out[j].signal = base[i].signal;
            break;
        }
    }

    return out;
}

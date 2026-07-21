#include "core.h"
#include <QStandardPaths>
#include <QDir>
#include <QFileInfo>
#include <QCoreApplication>
#include <QDebug>

#define LEFT 1
#define TOP  2
#define DIAG 3

#define SCORE_SAME 2
#define SCORE_MATCH 1
#define SCORE_MISMATCH -1
#define SCORE_INSERTION -1
#define SCORE_DELETION -1

#define MIN_MIS 15
#define MIN_CUT_MIS 10

QString Core::GetAppDataDir()
{
    //AppDataLocation 在 macOS 上解析为 ~/Library/Application Support/<applicationName>，
    //Windows 上为 C:/Users/<用户>/AppData/Roaming/<applicationName>。
    //applicationName 由 main() 设置为 "SoapTyping"。
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir;
}

void Core::SeedAppDataIfNeeded()
{
    const QString dstDir = GetAppDataDir() + "/DataBase";
    if(QFileInfo::exists(dstDir + "/SoapTypingDB.db"))
        return; //已有工作副本，绝不能覆盖(里面是用户积累的数据)

    //包内的 DataBase/ 是随程序分发的初始数据，只读；拷一份出来作为工作副本。
    const QString srcDir = QCoreApplication::applicationDirPath() + "/DataBase";
    QDir().mkpath(dstDir);
    const QFileInfoList files = QDir(srcDir).entryInfoList(QDir::Files | QDir::NoDotAndDotDot);
    for(const QFileInfo &fi : files)
    {
        const QString dst = dstDir + "/" + fi.fileName();
        if(!QFile::exists(dst))
            QFile::copy(fi.absoluteFilePath(), dst);
    }
}

Core::Core()
{
    //配置随用户走，而不是随安装包走：放包内的话，重装/升级一次用户设置就没了。
    m_pConfigSet = new QSettings(GetAppDataDir() + "/config.ini", QSettings::IniFormat);
}

Core::~Core()
{
    delete m_pConfigSet;
    m_pConfigSet = nullptr;
}

void Core::AnalysisAb1()
{

}

int Core::equal(char a, char b)//简并碱基有相同的碱基，认为是相同（H=Y H=W）
{
    int fa = formatMerge(a);
    int fb = formatMerge(b);

    return fa & fb;
}

char *Core::reverse(char *s)
{
    int m = strlen(s);
    int i;
    char *rs = (char*) malloc(sizeof(char)*(m+1));

    for(i = 0; i < m; i++)
        rs[i] = s[m-1-i];

    rs[m] = '\0';
    return rs;
}


bool Core::can_merge(char A, char B)
{
    if(A=='.' || B=='.')
        return false;
    if(B == 'N')
        return true;
    //return ((~formatMerge(A)) & formatMerge(B)) == 0;
    return equal(A, B);
}

void Core::GetFileAlignResult(FileAlignNew &file_align_new, FileAlignResult &result, bool /*auto_cut*/)
{
    if(strlen(file_align_new.consensus)==0 ||
            file_align_new.exclude_left_num+file_align_new.exclude_right_num >= (int)strlen(file_align_new.raw_seq))
    {
        result.isUnDefined =1;
        return;
    }


    FileAlignResultNew tmp_result;
    tmp_result.left_cut = file_align_new.exclude_left_num;
    tmp_result.right_cut = file_align_new.exclude_right_num;

    //寻找consensus和raw_seq的最大公共子序列，并调整边界，把结果序列保存到tmp_result中


//    qDebug()<<"---start------";
//    qDebug()<<file_align_new.consensus<<"\r\n";
//    qDebug()<<file_align_new.raw_seq<<"\r\n";

    Align_LCS_new(file_align_new.consensus, file_align_new.raw_seq, &tmp_result);

    //qDebug()<<tmp_result.consensus_alignment<<"\r\n";
    //qDebug()<<tmp_result.sample_alignment<<"\r\n";

    int ref_len = strlen(file_align_new.consensus);
    int seq_len = strlen(file_align_new.raw_seq);
    result.sampleAlign = (char*) malloc(sizeof(char) * (ref_len+1));
    result.baseMatchConsensusPos = (int*) malloc(sizeof(int) * (seq_len));
    if(tmp_result.is_match)
    {
        result.isUnDefined = 0;
        result.leftLimit = tmp_result.left_cut;
        result.rightLimit = tmp_result.right_cut;//seq_len -tmp_result.right_cut;


        for(int i=0;i<seq_len;i++)
        {
            result.baseMatchConsensusPos[i] = -1;
        }

        int cmp_len = tmp_result.consensus_alignment.size(); //比对后的参考序列，其大小大于ref_len
        int index = 0;
        int pos = tmp_result.left_cut;
        for(int i=0;i<cmp_len;i++)
        {
            if(tmp_result.consensus_alignment[i] !='-') //参考序列经过比对处理，可能存在缺失情况，需要过滤掉
            {
                if(tmp_result.sample_alignment[i]=='-')
                {
                    result.sampleAlign[index]='-';
                }
                else
                {
                    result.sampleAlign[index]= tmp_result.sample_alignment[i];
                    if(pos<seq_len)
                    {
                        result.baseMatchConsensusPos[pos++] = index+file_align_new.consensus_start;
                    }
                }
                index++;
            }
            else
            {
                pos++;
                result.rightLimit--;
            }
        }
        result.sampleAlign[ref_len] ='\0';
    }
    else
    {
        result.isUnDefined = 1;
    }
    //al.clear();

    //qDebug()<<result.sampleAlign;
}


// 碱基<->4bit 简并码的映射表。以查表替代原先的 switch：formatMerge/reFormatMerge
// 位于分型比对最内层循环(每个样本调用数百万次)，查表远快于分支跳转。
// 映射与原 switch 逐一等价，已对全部 256 个字符及 65536 对 mergeBases 组合穷举验证。
namespace {
struct MergeTables
{
    unsigned char fm[256];
    char rfm[48];
    MergeTables()
    {
        for(int i=0; i<256; ++i) fm[i] = 0x0;          // 含 '-' 和 '.' 均映射为 0x0
        fm[(unsigned char)'A']=0x1; fm[(unsigned char)'G']=0x2; fm[(unsigned char)'T']=0x4;
        fm[(unsigned char)'C']=0x8; fm[(unsigned char)'R']=0x3; fm[(unsigned char)'Y']=0xc;
        fm[(unsigned char)'W']=0x5; fm[(unsigned char)'S']=0xa; fm[(unsigned char)'M']=0x9;
        fm[(unsigned char)'K']=0x6; fm[(unsigned char)'B']=0xe; fm[(unsigned char)'D']=0x7;
        fm[(unsigned char)'H']=0xd; fm[(unsigned char)'V']=0xb; fm[(unsigned char)'N']=0xf;
        fm[(unsigned char)'*']=0x2f;

        for(int i=0; i<48; ++i) rfm[i] = '-';          // default -> '-'
        rfm[0x1]='A'; rfm[0x2]='G'; rfm[0x4]='T'; rfm[0x8]='C'; rfm[0x3]='R';
        rfm[0xc]='Y'; rfm[0x5]='W'; rfm[0xa]='S'; rfm[0x9]='M'; rfm[0x6]='K';
        rfm[0xe]='B'; rfm[0x7]='D'; rfm[0xd]='H'; rfm[0xb]='V'; rfm[0xf]='N';
        rfm[0x1f]='.';
    }
};
const MergeTables g_mergeTables; // 程序启动(单线程)时构造，之后只读，多线程安全
}

unsigned int Core::formatMerge(char A)
{
    return g_mergeTables.fm[(unsigned char)A];
}

char Core::reFormatMerge(unsigned int a)
{
    return a < 48 ? g_mergeTables.rfm[a] : '-';
}

char Core::mergeBases(char A, char B)
{
    unsigned int a = formatMerge(A);
    unsigned int b = formatMerge(B);
    return reFormatMerge(a|b);
}


QIcon Core::getIcon(int analysisType, int markType)
{
    return QIcon(QString(":/png/images/filetree%1%2.png").arg(markType).arg(analysisType));
}

QString Core::getAnalysisType(int type)
{
    switch(type)
    {
    case 0:
        return "Match(common)";
    case 1:
        return "Match(rare)";
    case 2:
        return "Match(bad quality)";
    case 3:
        return "Mismatch";
    default:
        return "Undefined";
    }
    return "Undefined";
}

QString Core::getMarkType(int type)
{
    switch(type)
    {
    case 0:
        return "OWNED";
    case 1:
        return "PENDING";
    case 2:
        return "REVIEWED";
    case 3:
        return "APPROVED";
    default:
        return "OWNED";
    }
    return "OWNED";
}

void Core::SetConfig(const QString &key, const QString &value)
{
    m_pConfigSet->setValue(key, value);
}

void Core::GetConfig(const QString &key,QString &value)
{
    value = m_pConfigSet->value(key).toString();
}

QString Core::GetResultDir()
{
    QString dir;
    GetConfig("path/ResultDir", dir);
    if(dir.isEmpty())
    {
        //默认放用户文档目录，而非 .app 包内：
        //  1) 包内目录会被重新打包/重装整个抹掉(存档是用户成果，丢不起)；
        //  2) 往已签名的包里写会破坏签名，将来做公证分发会被 Gatekeeper 拦下；
        //  3) 存档设计上就是给人归档、拷贝、发同事的，得让用户在访达里找得到。
        //DocumentsLocation 跨平台，Windows 自动对应 C:/Users/<用户>/Documents。
        dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
              + "/SOAPTyping";
        SetResultDir(dir);
    }
    QDir().mkpath(dir);   //目录可能被用户删掉或指向尚不存在的路径
    return dir;
}

void Core::SetResultDir(const QString &dir)
{
    SetConfig("path/ResultDir", dir);
}

QMap<QString, QString> Core::GetFileNameLocusMap()
{
    QMap<QString, QString> map;
    m_pConfigSet->beginGroup("FileNameLocusMap");
    const QStringList keys = m_pConfigSet->childKeys();
    for(const QString &key : keys)
    {
        const QString locus = key.trimmed().toUpper();
        const QString gene  = m_pConfigSet->value(key).toString().trimmed();
        if(!locus.isEmpty() && !gene.isEmpty())
        {
            map.insert(locus, gene);
        }
    }
    m_pConfigSet->endGroup();
    return map;
}

void Core::WriteConfigHelp()
{
    //说明以"键值对"而非注释的形式写进 config.ini：
    //QSettings 把 ini 当成一堆键值对，读进内存改一个再全量写回——注释在它眼里根本不存在，
    //写回时自然消失(用户打开一个文件、程序记一下 OpenDir 就会触发)。但它对不认识的键值对
    //是保留的，所以做成键值对，说明就能一直留在文件里。
    //说明单独成段，不放进 [FileNameLocusMap]：那一段里的每个键都会被当成位点，混不得。
    //段名与键名只能用 ASCII(非 ASCII 会被转义成 %U8BF4%U660E 这种)，值则不限。
    //
    //每次启动都重写：说明是随程序分发的文档，该跟着程序版本走。若"存在即跳过"，
    //将来说明改好了，老用户手里那份也永远不更新。
    static const char *kHelp[] = {
        "本段仅为说明，程序不读取。要启用请自行新建一段 [FileNameLocusMap]",
        "段内每行写 位点字母=基因名，例如 A=DQA1",
        "作用：把测序仪的原始命名 <样本>-<位点字母><外显子><F|R>.ab1",
        "      自动转成标准四段命名 <样本>_<基因>_<外显子><F|R>_<后缀>.ab1",
        "例：配置 A=DQA1 后，江广银-0715-a-A2F.ab1 会被当作",
        "      江广银-0715-a_DQA1_2F_-E2-SBT-F.ab1 处理，无需手工改名",
        "只改程序内部用的名字，磁盘上的原文件不会被改动",
        "默认为空，即不做任何转换；未配置的位点按未识别处理，由你在界面上手动指定",
    };

    m_pConfigSet->beginGroup("FileNameLocusMapHelp");
    const QStringList stale = m_pConfigSet->childKeys();
    for(const QString &key : stale)
    {
        m_pConfigSet->remove(key); //说明行数可能变少，先清掉旧的，避免残留
    }
    for(size_t i = 0; i < sizeof(kHelp)/sizeof(kHelp[0]); ++i)
    {
        m_pConfigSet->setValue(QString::number(i + 1), QString::fromUtf8(kHelp[i]));
    }
    m_pConfigSet->endGroup();
    m_pConfigSet->sync();
}

bool Core::isEqualPC(char A, char B)
{
    unsigned int a = formatMerge(A);
    unsigned int b = formatMerge(B);
    return (a|b)==a;
}


void Core::Align_LCS_new(const char *ref, const char *seq, FileAlignResultNew *result)
{
    int m = strlen(ref);
    int n = strlen(seq);
    if (m == 0 || n == 0) return;

    // Use thread_local to avoid massive allocations in tight loops across threads.
    // Instead of reallocating std::vector for every alignment, we reuse the capacity.
    thread_local std::vector<int> flat_matrix;
    thread_local std::vector<char> ref_back;
    thread_local std::vector<char> seq_back;

    int required_size = m * n;
    if (flat_matrix.size() < (size_t)required_size) {
        flat_matrix.resize(required_size);
    }
    // zero out the used part
    std::fill(flat_matrix.begin(), flat_matrix.begin() + required_size, 0);
    
    // Macro to access 2D data in the 1D flat vector
    #define M_VAL(i, j) flat_matrix[(i) * n + (j)]

    int maxscore = 0, x = 0, y = 0;

    for (int i = 0; i < m ; i++)
    {
        for (int j = 0; j < n ; j++)
        {
            if (equal(ref[i], seq[j]))
            {
                if (i == 0 || j == 0)
                {
                    M_VAL(i, j) = 1;
                }
                else
                {
                    M_VAL(i, j) = M_VAL(i - 1, j - 1) + 1;
                }
            }

            if (maxscore < M_VAL(i, j))
            {
                maxscore = M_VAL(i, j);
                x = i;
                y = j;
            }
        }
    }

    int ref_stop = x + 1;
    int seq_stop = y + 1;

    ref_back.clear();
    seq_back.clear();
    
    // Pre-reserve to avoid reallocations during push_back
    ref_back.reserve(m + n);
    seq_back.reserve(m + n);

    while (maxscore > 0)
    {
        ref_back.push_back(ref[x--]);
        seq_back.push_back(seq[y--]);
        maxscore--;
    }

    while (x >= 0)
    {
        ref_back.push_back(ref[x--]);
        seq_back.push_back('-');
    }

    std::reverse(ref_back.begin(), ref_back.end());
    std::reverse(seq_back.begin(), seq_back.end());

    int dif_num = 0;
    std::vector<char> ref_back_tmp;
    std::vector<char> seq_back_tmp;
    ref_back_tmp.reserve(m);
    seq_back_tmp.reserve(n);
    
    int ref_stop_tmp = ref_stop;
    int seq_stop_tmp = seq_stop;
    
    while (ref_stop < m && seq_stop < n)
    {
        if (equal(ref[ref_stop], seq[seq_stop]))
        {
            ref_back_tmp.push_back(ref[ref_stop]);
            seq_back_tmp.push_back(seq[seq_stop]);
            ref_stop++;
            seq_stop++;
        }
        else
        {
            ref_back_tmp.push_back('-');
            seq_back_tmp.push_back(seq[seq_stop]);
            seq_stop++;
            dif_num++;
        }
    }

    if(dif_num > 5) //不一致的过多
    {
        ref_stop = ref_stop_tmp;
        seq_stop = seq_stop_tmp;
    }
    else
    {
        ref_back.insert(ref_back.end(), ref_back_tmp.begin(), ref_back_tmp.end());
        seq_back.insert(seq_back.end(), seq_back_tmp.begin(), seq_back_tmp.end());
    }
    
    while (ref_stop < m)
    {
        ref_back.push_back(ref[ref_stop]);
        seq_back.push_back('-');
        ref_stop++;
    }

    result->consensus_alignment.append(ref_back.data(), ref_back.size());
    result->sample_alignment.append(seq_back.data(), seq_back.size());
    result->left_cut = y + 1;
    result->right_cut = seq_stop;
    result->is_match = true;
    
    #undef M_VAL
}

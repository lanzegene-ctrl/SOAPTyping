#include "fileprocessthreadtask.h"
#include "DataBase/soaptypingdb.h"
#include "Core/core.h"
#include <QtDebug>
#include <QTableWidgetItem>
#include <QRegularExpression>
#include <QSet>


fileprocessthreadtask::fileprocessthreadtask(const QStringList &filePathList)
{
    m_strlist = filePathList;
    getFileInfoData();
}

void fileprocessthreadtask::getFileInfoData()
{
    SoapTypingDB::GetInstance()->GetGsspMapToExonAndFR(m_map_ExonAndRF);

    SoapTypingDB::GetInstance()->GetCommonGsspMapToExonAndFR(m_map_CommonGssp);

    // 位点字母->基因 的映射，用于识别测序仪原始命名(如后缀 A2F 中的 A=DQA1)。
    // 全部取自 config.ini 的 [FileNameLocusMap] 段，代码里不留任何默认值：默认为空，
    // 即不做转换，原始命名一律按未识别处理，由用户在界面上手动指定。
    // 配置写法见 config.ini 的 [FileNameLocusMapHelp] 说明段(由 Core::WriteConfigHelp 写入)。
    m_locusMap = Core::GetInstance()->GetFileNameLocusMap();

    // 剔除基因名不在 geneTable 里的条目。配置是手写的，打错字在所难免；若放行，
    // 该文件会被判为"已识别"、带着一个不存在的基因走完整个流程，而 GetExonInfo 查不到
    // 基因时不会报错、只是让 ExonInfoS 保持未初始化，最终表现为满屏 undefined，
    // 界面上没有任何线索指向配置里的那个错字。这里挡掉并写日志，把它退回"未识别"，
    // 与未配置的位点表现一致。
    if(!m_locusMap.isEmpty())
    {
        QStringList geneNames;
        SoapTypingDB::GetInstance()->getGeneNames(geneNames);
        const QSet<QString> validGenes(geneNames.begin(), geneNames.end());
        for(auto it = m_locusMap.begin(); it != m_locusMap.end(); )
        {
            if(validGenes.contains(it.value()))
            {
                ++it;
            }
            else
            {
                qWarning() << "config.ini [FileNameLocusMap]" << it.key() << "=" << it.value()
                           << "指向的基因不存在于数据库，已忽略该条";
                it = m_locusMap.erase(it);
            }
        }
    }
}

bool fileprocessthreadtask::tryParseLabName(const QString &fileName, OpenFileTable &info)
{
    // 识别测序仪原始命名: <样本名>-<位点字母><外显子数字><F|R>.ab1 (如 24B0001-2-A2F.ab1)。
    // 仅在标准四段下划线命名解析失败时作为回退启用，免去分析前手工重命名。
    QString stem = fileName;
    if(stem.endsWith(".ab1", Qt::CaseInsensitive))
        stem.chop(4);
    int dash = stem.lastIndexOf('-');
    if(dash <= 0 || dash == stem.size() - 1)
        return false;
    const QString prefix = stem.left(dash);          //样本名(可含内部的 - )
    const QString suffix = stem.mid(dash + 1);        //位点字母+外显子数字+链
    QRegularExpression re("^([A-Za-z]+)([0-9]+)([FRfr])$");
    const QRegularExpressionMatch m = re.match(suffix);
    if(!m.hasMatch())
        return false;
    const QString locus = m.captured(1).toUpper();
    const auto it = m_locusMap.find(locus);
    if(it == m_locusMap.end())
        return false;                                 //未知位点，交给用户在界面手动指定
    info.sampleName = prefix.toUpper();
    info.geneName   = it.value();
    info.exonIndex  = m.captured(2);
    info.rOrF       = m.captured(3).toUpper();
    info.gsspName   = "";
    info.right      = true;

    //把文件名归一化成标准四段格式，后续一律用这个名字。
    //程序里多处假设文件名是 <样本>_<基因>_<外显子><F|R>_<后缀>.ab1 四段结构
    //(如 SoapTypingDB::saveFile 会 split("_") 后 removeAt(1))，原始命名只有一段，
    //会让这些地方越界——release 下 Qt 的 Q_ASSERT 被编译掉，直接 SIGBUS 崩溃。
    //在入口处归一化，胜过在每个使用点各打一个补丁。
    //样本段保留原始大小写(与既有的标准命名一致：文件名小写、sampleName 才转大写)。
    //注意只改内部名字，info.filePath 仍指向磁盘上的原文件，读取与存档拷贝都靠它。
    info.fileName = QString("%1_%2_%3%4_-E%3-SBT-%4.ab1")
                        .arg(prefix)
                        .arg(info.geneName)
                        .arg(info.exonIndex)
                        .arg(info.rOrF);
    return true;
}


fileprocessthreadtask::~fileprocessthreadtask()
{

}

void fileprocessthreadtask::FilePathProcess(const QString &filePath, OpenFileTable &info)
{
    info.right = true;
    info.filePath  = filePath;
    int pos = filePath.lastIndexOf('/');
    info.fileName = filePath.mid(pos+1); //eg:18B0139284-A-8551-D01_A_2F_D01.ab1

    QList<QStringView> part = QStringView(info.fileName).split(u'_');
    if(part.size() != 4)
    {
        //非标准四段命名：尝试识别测序仪原始命名(如 24B0001-2-A2F.ab1)，失败才判为未识别
        if(!tryParseLabName(info.fileName, info))
            info.right = false;
    }
    else
    {
        info.sampleName = part.at(0).toString().toUpper();
        info.geneName = part.at(1).toString();
        QString exonString = part.at(2).toString();
        if(exonString.size()==2 && (exonString.endsWith('F') || exonString.endsWith('R')))
        {
            info.exonIndex = exonString.at(0);
            info.rOrF = exonString.at(1);
            info.gsspName = "";
        }
        else
        {
            QMap<QString, ExonAndRF>::iterator it = m_map_ExonAndRF.find(exonString);
            if(it != m_map_ExonAndRF.end())
            {
                info.gsspName = exonString;
                info.exonIndex = it.value().exonIndex;
                info.rOrF = it.value().rOrF;
            }
            else {
                QMap<QString, ExonAndRF>::iterator it_common = m_map_CommonGssp.find(exonString);
                if(it_common != m_map_CommonGssp.end())//��Ȼ�������ļ������ǵ��������Ĳ����ļ����д���
                {
                    info.exonIndex = it_common.value().exonIndex;
                    info.rOrF = it_common.value().rOrF;
                    info.gsspName = "";
                }
                else
                {
                     info.right = false;
                }
            }
        }
    }
}

void fileprocessthreadtask::run()
{
    for(int i=0; i<m_strlist.size(); i++)
    {
        OpenFileTable info;
        FilePathProcess(m_strlist.at(i), info);
        emit processone(info);
    }
}

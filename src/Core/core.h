#ifndef CORE_H
#define CORE_H

#include "all_base_struct.h"
#include <QIcon>
#include <QMap>
#include <QSettings>

typedef struct _tagMyalign
{
    std::vector<char> ref_back;
    std::vector<char> seq_back;
    int ref_start;
    int ref_stop;
    int seq_start;
    int seq_stop;
}Myalign;

class Core
{
public:
    static Core *GetInstance()
    {
        static Core instance;
        return &instance;
    }
    ~Core();

    //—— 可写数据的落脚点 ————————————————————————————————————————
    //.app 包必须保持只读：包是签名的(往里写会让签名失效，公证分发会被 Gatekeeper 拦)、
    //可能装在 /Applications(需管理员权限)、升级时整包替换(写进去的全丢)。
    //故日志/配置/数据库一律放 ~/Library/Application Support/SoapTyping。
    //静态方法：Core 单例自身的构造要用它(QSettings 路径)，不能依赖实例。
    static QString GetAppDataDir();

    //首次运行把包内的初始数据(DataBase/)拷到 AppDataDir 作为工作副本。
    //已存在则跳过——否则会覆盖用户已积累的数据。
    static void SeedAppDataIfNeeded();

    void AnalysisAb1();
    void GetFileAlignResult(FileAlignNew &file_align_new, FileAlignResult &result, bool auto_cut);
    int equal(char a, char b);
    char *reverse(char *s);
    bool can_merge(char A, char B);
    unsigned int formatMerge(char A);
    char reFormatMerge(unsigned int a);
    char mergeBases(char A, char B);
    QIcon getIcon(int analysisType, int markType);
    QString getAnalysisType(int type);
    QString getMarkType(int type);
    void SetConfig(const QString &key, const QString &value);
    void GetConfig(const QString &key, QString &value);

    //Save/Load 的存档根目录。二者必须取自同一处，故收在 Core，
    //不再像原先那样在 savefiledlg.cpp 与 loadfiledlg.cpp 各定义一份 RESULTPATH。
    //取自配置项 path/ResultDir；未设置时给出默认值并落盘。
    QString GetResultDir();
    void    SetResultDir(const QString &dir);

    //位点字母 -> 基因名 的映射，用于识别测序仪原始命名(如 24B0001-2-A2F.ab1 里的 A)。
    //取自 config.ini 的 [FileNameLocusMap] 段，一个位点一行(A=DQA1)。新增位点改配置即可，
    //不必改代码。默认为空(该段不存在)，即不做转换——写法见 [FileNameLocusMapHelp] 段。
    QMap<QString, QString> GetFileNameLocusMap();

    //往 config.ini 写入 [FileNameLocusMapHelp] 说明段。它只是文档，程序不读取，
    //也不会让任何配置生效(默认仍是空白)。每次启动重写，保证与程序版本一致。
    void WriteConfigHelp();
    bool isEqualPC(char A, char B);
    void zzk(const char *ref, const char *seq, Myalign &zlign);
    bool zzk_boundary(const char *ref, const char *seq, Myalign &zlign, FileAlignResultNew *result);
    void Align_LCS_new(const char *ref, const char *seq, FileAlignResultNew *result);
private: //禁用构造函数
    Core();
    Core(const Core &) = delete;
    Core& operator=(const Core&) = delete;

private:
    QSettings *m_pConfigSet;                    //读写ini文件
};

#endif // CORE_H

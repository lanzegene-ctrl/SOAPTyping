#ifndef FILEPROCESSTHREADTASK_H
#define FILEPROCESSTHREADTASK_H

#include <QObject>
#include <QRunnable>
#include "all_base_struct.h"

class fileprocessthreadtask:public QObject,public QRunnable
{
    Q_OBJECT
public:
    fileprocessthreadtask(const QStringList &filePathList);
    ~fileprocessthreadtask();
    virtual void run();
    void getFileInfoData();
signals:
    void processone(const OpenFileTable &info);
private:
    void FilePathProcess(const QString &filePath, OpenFileTable &info);
    // 识别测序仪原始命名 <样本>-<位点字母><外显子><F|R>.ab1，成功填充 info 并返回 true
    bool tryParseLabName(const QString &fileName, OpenFileTable &info);
private:
    QStringList m_strlist;
    QMap<QString, ExonAndRF> m_map_ExonAndRF;
    QMap<QString, ExonAndRF> m_map_CommonGssp;
    QMap<QString, QString> m_locusMap; //位点字母 -> 基因名(如 A->DQA1, B->DQB1)，可配置
};

#endif // FILEPROCESSTHREADTASK_H

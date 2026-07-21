#include "reportdlg.h"
#include "ui_reportdlg.h"
#include "Core/core.h"
#include "DataBase/soaptypingdb.h"
#include <QFileDialog>
#include <QDate>
#include <QTime>
#include <QTextStream>
#include <QDir>
#include <QRegularExpression>
#include <QSet>

ReportDlg::ReportDlg(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::ReportDlg)
{
    ui->setupUi(this);
    ui->checkBox->setChecked(false); // 默认不勾选 ignore indel
    // 回填上次用的输出位数(Fields)。留空表示完整分辨率；只用外显子2 的实验室通常固定填 2，
    // 记住它免得每次重敲。首次运行无此配置，保持留空(完整分辨率)。
    QString lastFields;
    Core::GetInstance()->GetConfig("Set/ReportFields", lastFields);
    ui->lineEdit_fields->setText(lastFields);
    ConnectSignalandSlot();
    setDefaultPath();
}

ReportDlg::~ReportDlg()
{
    delete ui;
}


void ReportDlg::ConnectSignalandSlot()
{
    connect(ui->btnBrowse, &QPushButton::clicked, this, &ReportDlg::slotClickScanBt);
    connect(ui->btnSave, &QPushButton::clicked, this, &ReportDlg::slotClickSaveBt);
    connect(ui->btnExit, &QPushButton::clicked, this, &ReportDlg::close);
}

QString ReportDlg::buildDefaultFileName()
{
    QStringList sampleNames;
    SoapTypingDB::GetInstance()->getSampleNamesFromRealTimeDatabase(sampleNames);
    if (!sampleNames.isEmpty()) {
        int exonStart, exonEnd;
        QByteArray geneName;
        SoapTypingDB::GetInstance()->getExonIndexAndGeneBySampleName(sampleNames.first(), exonStart, exonEnd, geneName);
        if (!geneName.isEmpty()) {
            QString sampleName = sampleNames.first();
            QString gene = QString::fromUtf8(geneName);
            // 去除文件名中不合法的字符
            static const QRegularExpression invalidChars("[/\\\\:*?\"<>|]");
            sampleName.replace(invalidChars, "_");
            gene.replace(invalidChars, "_");
            return QString("%1_%2.xls").arg(sampleName).arg(gene);
        }
    }
    // 无样本时回退到时间命名
    return QString("%1_%2.xls").arg(QDate::currentDate().toString("yyyy_MM_dd"))
                               .arg(QTime::currentTime().toString("hh_mm_ss_zzz"));
}

void ReportDlg::setDefaultPath()
{
    QString strDir;
    Core::GetInstance()->GetConfig("path/ReportDir",strDir);
    if(strDir.isEmpty())
    {
        strDir = QDir::home().path();
        Core::GetInstance()->SetConfig("path/ReportDir",strDir);
    }

    QString strPath = QString("%1%2%3").arg(strDir).arg(QDir::separator()).arg(buildDefaultFileName());
    ui->lineEdit_path->setText(strPath);
}

void ReportDlg::setVersion(const QString &strVer)
{
    m_str_Version = strVer;
}

void ReportDlg::slotClickScanBt()
{
    QString strDir;
    Core::GetInstance()->GetConfig("path/ReportDir",strDir);

    QString strSelectDir= QFileDialog::getExistingDirectory(this, tr("Export"), strDir);
    if (!strSelectDir.isEmpty())
    {
        Core::GetInstance()->SetConfig("path/ReportDir",strSelectDir);

        QString strPath = QString("%1%2%3").arg(strSelectDir).arg(QDir::separator()).arg(buildDefaultFileName());

        ui->lineEdit_path->setText(strPath);
    }
}

void ReportDlg::printReport()
{
    QString strPath = ui->lineEdit_path->text();
    int i_num = ui->lineEdit_count->text().toInt();
    bool bignoreIndel = ui->checkBox->checkState();
    QFile file(strPath);
    if(!file.open(QFile::WriteOnly))
    {
        return;
    }

    // 先照旧把内容生成为制表符分隔文本(TSV)写进内存缓冲，最后统一转成 HTML 表格再落盘。
    // 这样下面所有既有的取数/分列/(U)标注逻辑一字不改，只更换最终外壳——TSV 本身不携带
    // 列宽，Excel 打开只能用默认窄列、(U) 常被截断；HTML 表格 Excel 也能识别，且能带列宽。
    QString tsv;
    QTextStream stream(&tsv);

    // 从 IPD-IMGT/HLA 的 Allele_status.txt 载入"未确认(Unconfirmed)"等位基因名单，报告里给这些
    // 基因加个 (U) 标记提示复核。Unconfirmed 指该序列仅一个实验室提交、未经独立确认，是数据质量
    // 提示，与"临床稀有"是两回事。文件与 Rare List.txt 同放 <AppData>/DataBase/；缺失则名单为空、
    // 不标注，报告照常输出——纯提示，不参与分型，也不影响任何列的取值。
    QSet<QString> unconfirmed;
    {
        QFile sf(Core::GetInstance()->GetAppDataDir() + "/DataBase/Allele_status.txt");
        if(sf.open(QFile::ReadOnly | QFile::Text))
        {
            QTextStream in(&sf);
            in.setEncoding(QStringConverter::Utf8);
            while(!in.atEnd())
            {
                const QString l = in.readLine();
                if(l.startsWith('#') || l.startsWith("Allele,")) //注释行与表头
                    continue;
                const QStringList f = l.split(',');
                if(f.size() > 3 && f.at(3) == "Unconfirmed")
                    unconfirmed.insert(f.at(0));
            }
        }
    }
    //等位基因名后按需追加 (U)。只作用于报告里显示的 Allele 列，其余列(如 -H)仍用原始名。
    const auto markAllele = [&unconfirmed](const QString &allele) -> QString {
        return unconfirmed.contains(allele) ? allele + " (U)" : allele;
    };

    //输出到前 fields 位并按此位数去重(留空/0 = 完整分辨率)。只用外显子2 等有限区段测序时，
    //一个样本常有成百个仅在 3/4 位上不同的等位基因组合，全列出来无法阅读(实测一个 DQB1 样本
    //800 行)；只保留到实验室实际需要的位数(如 2 位 DQB1*02:01)再去重，能把冗余压掉。
    //测全部外显子、能分到高位的项目留空即可保留完整分辨率——不硬编码 2 位。
    const int fields = ui->lineEdit_fields->text().toInt();
    //记住本次的 Fields，下次打开对话框回填。存原始文本(而非 toInt 结果)，保留"留空=完整"这一状态。
    Core::GetInstance()->SetConfig("Set/ReportFields", ui->lineEdit_fields->text().trimmed());
    const auto toNFields = [](const QString &allele, int n) -> QString {
        if(n <= 0) return allele;
        const QStringList parts = allele.split(':'); //DQB1*02:01:01:01 -> [DQB1*02,01,01,01]
        if(parts.size() <= n) return allele;         //本就不足 n 位，原样返回
        QStringList head;
        for(int k=0; k<n; ++k) head << parts.at(k);
        return head.join(':');
    };
    //显示用名字：完整分辨率保留 (U)；截位时不加 (U)——降到该位数后"是否已确认"已不对应单条序列。
    const auto dispAllele = [&](const QString &allele) -> QString {
        return fields > 0 ? toNFields(allele, fields) : markAllele(allele);
    };

    QString strtime;
    strtime.append(QDate::currentDate().toString("MM/dd/yyyy").trimmed());//"yyyy/MM/dd"
    strtime.append(" ");
    strtime.append(QTime::currentTime().toString("hh:mm:ss").trimmed());
    QString dbVersion;
    SoapTypingDB::GetInstance()->getGeneVersion(dbVersion);
    if(dbVersion.trimmed().isEmpty())
        dbVersion = "N/A";
    QString version = QString("Reported by Soaptyping V%1  Database: %2  %3").arg(m_str_Version).arg(dbVersion).arg(strtime);
    if(!unconfirmed.isEmpty() && fields <= 0) //有名单才给图例；截位模式不显示 (U)，图例也就不给
        version.append("  |  (U) = Unconfirmed allele in IPD-IMGT/HLA");
    //Info 列打包了稀有标记与外显子覆盖标记(两条等位基因拼在一起)，符号不自明，给个图例。
    version.append("  |  Info: r = rare allele;  - = fully covers sequenced exons;  *N = allele's exon N not in database");
    //Type 列取值含义：Auto = 软件自动定型；GSSP = 经 GSSP 解歧后的合并结果；Manual = 人工指定。
    version.append("  |  Type: Auto / GSSP / Manual");
    stream<<version<<"\n"<<"\n"<<"Final Typing Summary\n";

    //两种模式的表头必须与下面各分支实际写入的列一一对应(尤其 i_num!=0 分支原先漏了 -H 两列)。
    if(i_num == 0) //不输出错配数
        stream<<"Sample\tAllele1\tAllele2\tInfo\tIndel\tType\tAllele1-H\tAllele2-H\n";
    else
        stream<<"Sample\tAllele1\tAllele2\tMismatch\tInfo\tIndel\tType\tAllele1-H\tAllele2-H\n";

    QStringList sampleNames;
    SoapTypingDB::GetInstance()->getSampleNamesFromRealTimeDatabase(sampleNames);
    int start, end;
    for(int i=0; i<sampleNames.size(); i++)
    {
        SoapTypingDB::GetInstance()->getSampleStartEndBySampleName(sampleNames.at(i), start, end);
        stream<<sampleNames.at(i);
        QString result;
        bool isdo=false;
        QSet<QString> emitted; //本样本已输出的 n 位组合，fields>0 时据此去重
        int type = SoapTypingDB::GetInstance()->getResultFromRealTimeDatabaseBySampleName(sampleNames.at(i), result);
        if(type==0)
        {
            QStringList list = result.split(";", Qt::SkipEmptyParts);
            int num=0;
            for(int i=0; i<list.size(); i++)
            {
                QStringList line = list.at(i).split(",", Qt::SkipEmptyParts);
                QStringList data1 = line.at(1).split(":",Qt::SkipEmptyParts); //新增
                QStringList data2 = line.at(2).split(":",Qt::SkipEmptyParts); //新增
                if(bignoreIndel && line.at(3) != "0")
                {
                    if(SoapTypingDB::GetInstance()->isIndelInRange(line.at(1),start, end) ||
                       SoapTypingDB::GetInstance()->isIndelInRange(line.at(2), start, end))
                        continue;
                }
                const QString a1 = dispAllele(line.at(1));
                const QString a2 = dispAllele(line.at(2));
                if(i_num==0)
                {
                    if(line.at(0)=="0")
                    {
                        if(fields>0){ const QString key=a1+"|"+a2; if(emitted.contains(key)) continue; emitted.insert(key); }
                        isdo = true;

                        stream<<"\t"<<a1<<"\t"<<a2<<"\t"<<line.at(4)<<"\t"<<line.at(3)
                             <<"\t"<<"Auto"<<"\t"<<data1[0] + ":" + data1[1]<<"\t"<<data2[0]+":"+data2[1]<<"\n";
                    }
                    else
                        break;
                }
                else if(i_num !=0)
                {
                    if(fields>0){ const QString key=a1+"|"+a2; if(emitted.contains(key)) continue; emitted.insert(key); }
                    isdo = true;

                    stream<<"\t"<<a1<<"\t"<<a2<<"\t"<<line.at(0)<<"\t"<<line.at(4)
                         <<"\t"<<line.at(3)<<"\t"<<"Auto"<<"\t"<<data1[0] + ":" + data1[1]<<"\t"<<data2[0]+":"+data2[1]<<"\n";
                    num++;
                    if(num>=i_num)
                        break;
                }
            }
        }
        else if(type==1)
        {
            QStringList list = result.split(";", Qt::SkipEmptyParts);
            int num=0;
            for(int i=0; i<list.size(); i++)
            {
                QStringList line = list.at(i).split(",", Qt::SkipEmptyParts);
                QStringList data1 = line.at(1).split(":",Qt::SkipEmptyParts); //新增
                QStringList data2 = line.at(2).split(":",Qt::SkipEmptyParts); //新增
                if(bignoreIndel && line.at(3) != "0")
                {
                    if(SoapTypingDB::GetInstance()->isIndelInRange(line.at(1),start, end) ||
                       SoapTypingDB::GetInstance()->isIndelInRange(line.at(2), start, end))
                        continue;
                }
                const QString a1 = dispAllele(line.at(1));
                const QString a2 = dispAllele(line.at(2));
                if(i_num==0)
                {
                    if(line.at(0).at(0) =='0')
                    {
                        if(fields>0){ const QString key=a1+"|"+a2; if(emitted.contains(key)) continue; emitted.insert(key); }
                        isdo = true;
                        stream<<"\t"<<a1<<"\t"<<a2<<"\t"<<line.at(4)<<"\t"<<line.at(3)
                             <<"\t"<<"GSSP"<<"\t"<<data1[0] + ":" + data1[1]<<"\t"<<data2[0]+":"+data2[1]<<"\n";
                    }
                    else
                        break;
                }
                else if(i_num !=0)
                {
                    if(fields>0){ const QString key=a1+"|"+a2; if(emitted.contains(key)) continue; emitted.insert(key); }
                    isdo = true;

                    stream<<"\t"<<a1<<"\t"<<a2<<"\t"<<line.at(0)<<"\t"<<line.at(4)<<"\t"
                         <<line.at(3)<<"\t"<<"GSSP"<<"\t"<<data1[0] + ":" + data1[1]<<"\t"<<data2[0]+":"+data2[1]<<"\n";

                    num++;
                    if(num>=i_num)
                        break;
                }
            }
        }
        else if (type == 2)
        {
            QStringList pair = result.split(",", Qt::SkipEmptyParts);
            isdo = true;
            //人工指定结果只有一对，无需去重；仍按 fields 截位显示。
            if(i_num == 0)
                stream<<"\t"<<dispAllele(pair.at(0))<<"\t"<<dispAllele(pair.at(1))<<"\t"<<"\t"<<"\t"<<"Manual"<<"\n";
            else
                stream<<"\t"<<dispAllele(pair.at(0))<<"\t"<<dispAllele(pair.at(1))<<"\t"<<"\t"<<"\t"<<"\t"<<"Manual"<<"\n";
        }
        if(isdo)
        {
            stream<<"\n";
        }
        else
        {
            //没有可输出的结果：type==3 表示样本压根没分型；type 0/1 在"仅列完美匹配"(i_num==0)
            //模式下、若最佳候选仍有错配也会走到这里。原先只留空行，报告里表现为"有名字、无内容"，
            //看不出是没测出来、有错配、还是被过滤。这里显式写明，消除沉默的空白。
            const QString note = (type==3) ? "No typing result" : "No perfect-match pair";
            stream<<"\t"<<note<<"\n\n";
        }
    }

    //把上面生成的 TSV 转成 HTML 表格。每行按 \t 拆成单元格，逐个转义后包进 <td>。
    //列宽靠 CSS：white-space:nowrap 让每列按内容自适应、绝不换行截断，(U) 始终可见，
    //省去手动拉宽。Excel 打开这种 .xls(实为 HTML)会认表格并套用样式；首次打开会弹一次
    //"格式与扩展名不符"的提示，点确定即可。
    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out.setGenerateByteOrderMark(true);
    out << "<html><head><meta charset=\"utf-8\">"
           "<style>"
           "body{font-family:-apple-system,'Microsoft YaHei',sans-serif;font-size:13px;}"
           "table{border-collapse:collapse;}"
           "th,td{border:1px solid #ccc;padding:3px 12px;white-space:nowrap;text-align:left;}"
           "th{background:#f0f0f0;font-weight:bold;}"
           "tr.title td{border:none;padding:2px 0;white-space:normal;}"
           "tr.spacer td{border:none;height:6px;padding:0;}"
           "</style></head><body><table>\n";

    const QStringList lines = tsv.split('\n');
    for(const QString &ln : lines)
    {
        if(ln.isEmpty())
        {
            out << "<tr class=\"spacer\"><td colspan=\"20\"></td></tr>\n";
            continue;
        }
        const QStringList cells = ln.split('\t');
        if(cells.size() == 1) //版本行、"Final Typing Summary" 等单元格标题行
        {
            out << "<tr class=\"title\"><td colspan=\"20\">" << cells.at(0).toHtmlEscaped() << "</td></tr>\n";
            continue;
        }
        const bool isHeader = (cells.at(0) == "Sample"); //列名行用 <th>
        out << "<tr>";
        for(const QString &c : cells)
        {
            const QString tag = isHeader ? "th" : "td";
            out << "<" << tag << ">" << c.toHtmlEscaped() << "</" << tag << ">";
        }
        out << "</tr>\n";
    }
    out << "</table></body></html>\n";

    file.close();
}

void ReportDlg::slotClickSaveBt()
{
    printReport();
    close();
}

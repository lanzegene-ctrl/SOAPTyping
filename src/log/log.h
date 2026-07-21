#ifndef   _MACRO_LogModule
#define   _MACRO_LogModule
#include <stdio.h>
#include "macro_define.h"

/* 每个线程的buffer size*/
#define   _LOG_BUFFSIZE  1024*1024*4
/* 当前进程的 Stream IO buffer size*/
#define   _SYS_BUFFSIZE  1024*1024*8
/* log 文件字符串路径最大长度*/
#define	  _LOG_PATH_LEN  250
/* 日志对应的模块名*/
#define   _LOG_MODULE_LEN 32

typedef  enum LogLevel {  
	LL_DEBUG = 1,
	LL_TRACE = 2,
	LL_NOTICE = 3, 
	LL_WARNING = 4, 
	LL_ERROR = 5,
}LogLevel;

/**
*	Log_Writer  日志类
*/
class Log_Writer
{
	public:
		Log_Writer()
		{
			m_system_level = LL_NOTICE;
			fp = NULL;
			m_issync = false;
			m_isappend = true;
			m_filelocation[0] ='\0'; 
		}
		~Log_Writer(){
			logclose();
		}
        bool loginit(LogLevel l, const  char *filelocation, bool append = true, bool issync = true);
		bool log(LogLevel l,const char *logformat,...);
		LogLevel get_level();
		bool logclose();
	private:
		const char* logLevelToString(LogLevel l);
		bool checklevel(LogLevel l);
		int premakestr(char* m_buffer, LogLevel l);
		bool _write(char *_pbuffer, int len);
	private:
		enum LogLevel m_system_level;
		FILE* fp;
		bool m_issync;
		bool m_isappend;
		char m_filelocation[_LOG_PATH_LEN];
		//thread_local 是 C++11 标准写法；原先用的 __thread 是 GCC/Clang 扩展，MSVC 不支持。
		//语义等价：每线程一份独立缓冲区。
		static thread_local char m_buffer[_LOG_BUFFSIZE];
		//此场景下不必担心线程局部存储带来资源 leak，也不必担心多个 Log_Writer 互相干扰，
		//因为一个线程同一时间只有一个 Log_Writer 在干活，干完之后 m_buffer 就 reset 了
		//所以即便一个线程用户多个Log_Write串行(因为一个线程内的运行态只有串行) 也是线程安全的！！！
};

extern Log_Writer WARN_W;
extern Log_Writer INFO_W;

/**
 * LogLevel 日志级别
 * p_modulename 模块名 如mysql
 * p_logdir  日志输出目录
 * */
bool log_init(LogLevel l, const char* p_modulename, const char* p_logdir);
#endif

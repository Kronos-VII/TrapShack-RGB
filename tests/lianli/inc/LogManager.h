#pragma once
void LogAppend(int, const char*, ...);
#define LOG_WARNING(...) LogAppend(1,__VA_ARGS__)
#define LOG_INFO(...) LogAppend(2,__VA_ARGS__)

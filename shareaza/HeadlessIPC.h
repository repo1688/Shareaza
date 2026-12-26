#pragma once

#include <cstdint>
#include <string>

// 深度去 GUI 阶段 3：以命名管道 + 随机令牌替代 WM_COPYDATA 单实例 IPC。
// 管道 ACL 限定当前用户，且每条消息必须携带首次启动时生成的随机令牌。
enum HeadlessIPCCmd : uint32_t
{
	IPC_ADDDOWNLOAD = 1,	// payload: url\0destdir\0 (UTF-16)
	IPC_OPEN		= 2,	// payload: path/url (UTF-16)
	IPC_SCHEDULER	= 3,	// payload: scheduler task string (UTF-16)
	IPC_SHUTDOWN	= 4,	// payload: unused
};

bool HeadlessIPCStartServer();
void HeadlessIPCStopServer();

// 向已运行的首实例发送命令；返回 true 表示写入成功。
bool HeadlessIPCSend(uint32_t nCmd, const std::wstring& sPayload);

// 由主线程任务泵调用，取出待执行命令（保持与原 WM_COPYDATA 相同的线程归属）。
bool HeadlessIPCPop(uint32_t& nCmd, std::wstring& sPayload);

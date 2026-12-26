#include <lutra-gfx/GpuTimer.h>
#include <lutra-gfx/CommandBuffer.h>
#include "internal/CommandBufferInternal.h"

namespace lgx
{
	GpuTimer::GpuTimer(CommandBuffer& cmd_buf, const char* name)
		: cmd_buf(cmd_buf)
		, index(cmd_buf.internal->StartTimer(name))
	{
	}

	GpuTimer::~GpuTimer()
	{
		cmd_buf.internal->StopTimer(index);
	}
}

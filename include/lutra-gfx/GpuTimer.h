#pragma once
#include "CommonStructs.h"

namespace lgx
{
	class CommandBuffer;

	/* Measures how long the GPU takes for what is recorded to a command buffer while the timer exists. That starts when
	   everything before it is done, so timers that follow each other do not measure the same time twice. A timer inside of
	   another one is a part of its time too.

	   CommandBuffer::GpuTimes has the results. A timer can not start between BeginRendering and EndRendering, and has to be
	   gone when the command buffer is submitted or reset. */
	class GpuTimer
	{
	public:
		GpuTimer(CommandBuffer& cmd_buf, const char* name);
		~GpuTimer();

		GpuTimer(const GpuTimer&) = delete;
		GpuTimer& operator=(const GpuTimer&) = delete;

	private:
		CommandBuffer& cmd_buf;
		u32 index{};
	};
}

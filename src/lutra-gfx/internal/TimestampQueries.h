#pragma once
#include <lutra-gfx/CommandBuffer.h>
#include "GraphicsContextInternal.h"
#include <string>
#include <vector>

namespace lgx
{
	/* The times on the GPU at which the timers of a command buffer start and stop */
	class TimestampQueries
	{
	public:
		TimestampQueries() = default;
		TimestampQueries(GraphicsContextInternal& ctx);

		/* Returns the index of the timer, for Stop */
		u32 Start(vk::CommandBuffer cmd_buf, const char* name);
		void Stop(vk::CommandBuffer cmd_buf, u32 timer);

		/* Has to be called when the command buffer is submitted */
		void SetSubmitted();

		/* Reads the times if the timers were submitted. The GPU has to be done with them. */
		void ReadTimes();

		/* Makes room for the timers of the next recording */
		void Clear();

		const std::vector<GpuTime>& Times() const { return times; }

	private:
		void WriteTimestamp(vk::CommandBuffer cmd_buf, u32 query);
		u64 ReadTimestamp(u32 query) const;

		vk::Device device{};

		/* No bits if the GPU has no timestamps */
		u64 valid_bits{};
		double milliseconds_per_tick{};

		std::vector<vk::UniqueQueryPool> pools{};
		std::vector<std::string> timer_names{};
		u32 running_timer_count{};
		bool is_submitted{ false };
		std::vector<GpuTime> times{};
	};
}

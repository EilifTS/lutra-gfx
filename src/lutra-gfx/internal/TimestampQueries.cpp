#include "TimestampQueries.h"

namespace lgx
{
	static constexpr u32 queries_per_timer = 2;
	static constexpr u32 queries_per_pool = 64;

	static u64 get_valid_bits(const GraphicsContextInternal& ctx)
	{
		const u32 valid_bit_count = ctx.physical_device.getQueueFamilyProperties()[ctx.queue_family_index].timestampValidBits;
		constexpr u32 most_bits = 64;
		return valid_bit_count == 0 ? 0 : ~u64(0) >> (most_bits - valid_bit_count);
	}

	TimestampQueries::TimestampQueries(GraphicsContextInternal& ctx)
		: device(*ctx.device)
		, valid_bits(get_valid_bits(ctx))
	{
		constexpr double nanoseconds_per_millisecond = 1e6;
		milliseconds_per_tick = ctx.limits.timestampPeriod / nanoseconds_per_millisecond;
	}

	u32 TimestampQueries::Start(vk::CommandBuffer cmd_buf, const char* name)
	{
		running_timer_count++;
		const u32 timer = static_cast<u32>(timer_names.size());
		timer_names.push_back(name);

		const u32 query = queries_per_timer * timer;
		const u32 pool_index = query / queries_per_pool;
		const bool is_first_of_pool = query % queries_per_pool == 0;
		if (is_first_of_pool && valid_bits != 0)
		{
			if (pool_index == pools.size())
			{
				pools.push_back(VkCheck(device.createQueryPoolUnique({
					.queryType = vk::QueryType::eTimestamp,
					.queryCount = queries_per_pool,
				})));
			}
			cmd_buf.resetQueryPool(*pools[pool_index], 0, queries_per_pool);
		}

		WriteTimestamp(cmd_buf, query);
		return timer;
	}

	void TimestampQueries::Stop(vk::CommandBuffer cmd_buf, u32 timer)
	{
		assert(running_timer_count > 0);
		running_timer_count--;
		WriteTimestamp(cmd_buf, queries_per_timer * timer + 1);
	}

	void TimestampQueries::SetSubmitted()
	{
		assert(running_timer_count == 0);
		is_submitted = true;
	}

	void TimestampQueries::ReadTimes()
	{
		if (!is_submitted)
		{
			return;
		}
		is_submitted = false;

		times.clear();
		if (valid_bits == 0)
		{
			return;
		}
		for (u32 timer = 0; timer < timer_names.size(); timer++)
		{
			const u32 start_query = queries_per_timer * timer;
			const u64 ticks = (ReadTimestamp(start_query + 1) - ReadTimestamp(start_query)) & valid_bits;
			times.push_back({ .name = timer_names[timer], .milliseconds = milliseconds_per_tick * static_cast<double>(ticks) });
		}
	}

	void TimestampQueries::Clear()
	{
		assert(running_timer_count == 0);
		timer_names.clear();
	}

	void TimestampQueries::WriteTimestamp(vk::CommandBuffer cmd_buf, u32 query)
	{
		if (valid_bits == 0)
		{
			return;
		}

		/* The end of the pipeline is only reached when everything before it is done. The top would be reached while the GPU still
		   works on what came before, which would then be measured too. */
		cmd_buf.writeTimestamp(vk::PipelineStageFlagBits::eBottomOfPipe, *pools[query / queries_per_pool], query % queries_per_pool);
	}

	u64 TimestampQueries::ReadTimestamp(u32 query) const
	{
		u64 timestamp = 0;
		VkCheck(device.getQueryPoolResults(*pools[query / queries_per_pool], query % queries_per_pool, 1, sizeof(timestamp), &timestamp, sizeof(timestamp), vk::QueryResultFlagBits::e64));
		return timestamp;
	}
}

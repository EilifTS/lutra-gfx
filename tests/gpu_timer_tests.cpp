#include <gtest/gtest.h>
#include <lutra-gfx/Buffer.h>
#include <lutra-gfx/CommandBuffer.h>
#include <lutra-gfx/GpuTimer.h>
#include <lutra-gfx/GraphicsContext.h>
#include <string>
#include <vector>

using namespace lgx;

namespace
{
	/* Takes the GPU a while to fill */
	constexpr u64 large_size = 64 * 1024 * 1024;

	std::vector<std::string> GetNames(const std::vector<GpuTime>& times)
	{
		std::vector<std::string> names{};
		for (const GpuTime& time : times)
		{
			names.push_back(time.name);
		}
		return names;
	}
}

TEST(GpuTimer, OnlyMeasuresWhatIsRecordedWhileItExists)
{
	GraphicsContext ctx("Test context");
	Buffer buffer(ctx, large_size, BufferType::StorageBuffer);

	CommandBuffer cmd_buf(ctx);
	{
		const GpuTimer timer(cmd_buf, "Nothing before");
	}
	{
		const GpuTimer timer(cmd_buf, "Fill");
		cmd_buf.FillBuffer(buffer, 1);
	}
	{
		const GpuTimer timer(cmd_buf, "Nothing after");
	}
	SubmitAndWait(ctx, cmd_buf);

	const std::vector<GpuTime>& times = cmd_buf.GpuTimes();
	ASSERT_EQ(GetNames(times), (std::vector<std::string>{ "Nothing before", "Fill", "Nothing after" }));
	EXPECT_GT(times[1].milliseconds, 2.0 * times[0].milliseconds);
	EXPECT_GT(times[1].milliseconds, 2.0 * times[2].milliseconds);
}

TEST(GpuTimer, InsideOfAnother_IsPartOfItsTime)
{
	GraphicsContext ctx("Test context");
	Buffer buffer(ctx, large_size, BufferType::StorageBuffer);

	CommandBuffer cmd_buf(ctx);
	{
		const GpuTimer outer(cmd_buf, "Outer");
		const GpuTimer inner(cmd_buf, "Inner");
		cmd_buf.FillBuffer(buffer, 1);
	}
	SubmitAndWait(ctx, cmd_buf);

	const std::vector<GpuTime>& times = cmd_buf.GpuTimes();
	ASSERT_EQ(GetNames(times), (std::vector<std::string>{ "Outer", "Inner" }));
	EXPECT_GT(times[1].milliseconds, 0.0);
	EXPECT_GE(times[0].milliseconds, times[1].milliseconds);
}

TEST(GpuTimer, Many_AllHaveATime)
{
	GraphicsContext ctx("Test context");
	std::vector<std::string> names{};
	for (int i = 0; i < 100; i++)
	{
		names.push_back("Timer " + std::to_string(i));
	}

	CommandBuffer cmd_buf(ctx);
	for (const std::string& name : names)
	{
		const GpuTimer timer(cmd_buf, name.c_str());
	}
	SubmitAndWait(ctx, cmd_buf);

	EXPECT_EQ(GetNames(cmd_buf.GpuTimes()), names);
}

TEST(GpuTimer, AfterReset_TimesStayUntilTheNextSubmissionIsDone)
{
	GraphicsContext ctx("Test context");
	CommandBuffer cmd_buf(ctx);
	{
		const GpuTimer timer(cmd_buf, "First");
	}
	SubmitAndWait(ctx, cmd_buf);

	cmd_buf.Reset();
	{
		const GpuTimer timer(cmd_buf, "Second");
	}
	EXPECT_EQ(GetNames(cmd_buf.GpuTimes()), (std::vector<std::string>{ "First" }));
	SubmitAndWait(ctx, cmd_buf);
	EXPECT_EQ(GetNames(cmd_buf.GpuTimes()), (std::vector<std::string>{ "Second" }));

	cmd_buf.Reset();
	SubmitAndWait(ctx, cmd_buf);
	EXPECT_TRUE(cmd_buf.GpuTimes().empty());
}

// Private test entry point, included beside the actual allocator implementation.
#pragma once
#include <thread>

bool IMLRegisterAllocator_PrivateOverlapWait(const std::atomic_bool* stop)
{
	IMLSegment segment{};
	raLivenessRange root{}, loop{};
	root.imlSegment = &segment; loop.imlSegment = &segment;
	root.interval.SetInterval(0, true, 2, true);
	loop.interval.SetInterval(0, true, 2, true);
	loop.SetPhysicalRegister(0);
	segment.raInfo.linkedList_allSubranges = &loop;
	loop.link_allSegmentRanges.next = &loop;
	IMLPhysRegisterSet pool; pool.SetAllAvailable();
	const bool cancelled = !PPCRecRA_MaskOverlappingPhysRegForGlobalRange(&root, pool, stop);
	segment.raInfo.linkedList_allSubranges = nullptr;
	return cancelled;
}

bool VerifyPPCRecompilerCancellation()
{
	const auto fingerprint = [](unsigned count, const std::atomic_bool* stop) {
		ppcImlGenContext_t context{};
		auto* segment = context.NewSegment();
		segment->SetEnterable(0x02000000);
		segment->nextSegmentIsUncertain = true;
		IMLRegisterAllocatorParameters parameters;
		parameters.cancelRequested = stop;
		for (unsigned i = 0; i < 4; ++i) parameters.GetPhysRegPool(IMLRegFormat::I64).SetAvailable(i);
		std::vector<IMLReg> regs;
		for (unsigned i = 0; i < count; ++i) {
			regs.emplace_back(IMLRegFormat::I64, IMLRegFormat::I64, 0, static_cast<IMLRegID>(i));
			parameters.regIdToName[i] = static_cast<IMLName>(PPCREC_NAME_R0 + i);
			context.mappedRegs[static_cast<IMLName>(PPCREC_NAME_R0 + i)] = regs.back();
			segment->AppendInstruction()->make_r_name(regs.back(), static_cast<IMLName>(PPCREC_NAME_R0 + i));
		}
		for (unsigned i = 1; i < count; ++i)
			segment->AppendInstruction()->make_r_r_r(PPCREC_IML_OP_ADD, regs[0], regs[0], regs[i]);
		for (unsigned i = 0; i < count; ++i)
			segment->AppendInstruction()->make_name_r(static_cast<IMLName>(PPCREC_NAME_R0 + i), regs[i]);
		if (!IMLRegisterAllocator_AllocateRegisters(&context, parameters)) return std::string{};
		if (segment->raInfo.linkedList_allSubranges || !segment->raInfo.linkedList_perVirtualRegister.empty()) return std::string{};
		std::string result;
		for (const auto& instruction : segment->imlList) {
			std::string text;
			IMLDebug_DisassembleInstruction(instruction, text);
			result += text + '\n';
		}
		return result;
	};
	std::atomic_bool stop{false};
	for (unsigned count = 2; count <= 16; ++count) {
		const auto original = fingerprint(count, nullptr);
		if (original.empty() || original != fingerprint(count, &stop)) return false;
	}
	// A stop already pending must still free pooled liveness ranges.
	{
		ppcImlGenContext_t context{};
		auto* segment = context.NewSegment();
		IMLRA_CreateRange(&context, segment, 0, PPCREC_NAME_R0, raInstructionEdge(0, true), raInstructionEdge(1, false));
		IMLRegisterAllocatorParameters parameters;
		parameters.cancelRequested = &stop;
		stop = true;
		if (IMLRegisterAllocator_AllocateRegisters(&context, parameters) || segment->raInfo.linkedList_allSubranges ||
			!segment->raInfo.linkedList_perVirtualRegister.empty()) return false;
	}
	// Reproduce an unbounded overlap traversal without allocating guest memory.
	// The old implementation never returns; the checkpoint must release the join.
	stop = false;
	IMLSegment segment{};
	raLivenessRange root{}, loop{};
	root.imlSegment = &segment; loop.imlSegment = &segment;
	root.interval.SetInterval(0, true, 2, true);
	loop.interval.SetInterval(0, true, 2, true);
	loop.SetPhysicalRegister(0);
	segment.raInfo.linkedList_allSubranges = &loop;
	loop.link_allSegmentRanges.next = &loop;
	std::atomic_bool entered{false}, finished{false};
	bool completed = true;
	std::thread worker([&] {
		IMLPhysRegisterSet pool; pool.SetAllAvailable();
		entered = true;
		completed = PPCRecRA_MaskOverlappingPhysRegForGlobalRange(&root, pool, &stop);
		finished = true;
	});
	while (!entered.load()) std::this_thread::yield();
	std::this_thread::sleep_for(std::chrono::milliseconds(5));
	const bool inFlight = !finished.load();
	const auto start = std::chrono::steady_clock::now();
	stop = true;
	worker.join();
	segment.raInfo.linkedList_allSubranges = nullptr;
	if (!inFlight || completed || std::chrono::steady_clock::now() - start > std::chrono::seconds(1)) return false;
	stop = false;
	if (fingerprint(8, &stop).empty()) return false;
	std::fputs("Recompiler cancellation: 15 normal-output comparisons, pooled-range cleanup, in-flight overlap stop, restart passed\n", stderr);
	return true;
}

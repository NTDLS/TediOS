	.file "SystemCall.S"
	.text
	.globl	SysCall
	.type	SysCall, @function

# extern "C" uintptr_t SysCall(uint uNumber, uintptr_t uP1, uintptr_t uP2, uintptr_t uP3, uintptr_t uP4, uintptr_t uP5)
# C has the parameters in RDI, RSI, RDX, RCX, R8 and R9. The kernel takes them where they are, but the processor puts the
# return address in RCX, so that one moves. The kernel keeps all registers except RAX, RCX and R11.
SysCall:
	movl	%edi,%eax
	movq	%rcx,%r10
	syscall
	ret

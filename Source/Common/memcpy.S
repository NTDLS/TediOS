	.file "memcpy.s"
	.text
	.balign	16,,7
	.globl	memcpy

#ifdef __x86_64__
# void *memcpy(void *pTo (%rdi), const void *pFrom (%rsi), size_t uBytes (%rdx))
memcpy:
	movq	%rdi,%rax
	movq	%rdx,%rcx
	shrq	$3,%rcx
	rep
	movsq
	movl	%edx,%ecx		# What is left, less than 8 bytes.
	andl	$7,%ecx
	rep
	movsb
	ret
#else
memcpy:
	pushl	%ebp
	movl	%esp,%ebp
	pushl	%esi
	pushl	%edi
	movl	8(%ebp),%edi
	movl	12(%ebp),%esi
	movl	16(%ebp),%ecx
	call	__movedata
	popl	%edi
	popl	%esi
	movl	8(%ebp),%eax
	leave
	ret
#endif

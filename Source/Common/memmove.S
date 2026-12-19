	.file "memmove.s"
	.globl	memmove

#ifdef __x86_64__
# void *memmove(void *pTo (%rdi), const void *pFrom (%rsi), size_t uBytes (%rdx))
# Copies from the end if the start of the target is in the source, otherwise like memcpy().
memmove:
	movq	%rdi,%rax
	movq	%rdi,%rcx
	subq	%rsi,%rcx		# Negative becomes very large.
	cmpq	%rdx,%rcx
	jb	backwards
	movq	%rdx,%rcx
	shrq	$3,%rcx
	rep
	movsq
	movl	%edx,%ecx
	andl	$7,%ecx
	rep
	movsb
	ret
backwards:
	std
	leaq	-1(%rdi,%rdx),%rdi	# The last byte.
	leaq	-1(%rsi,%rdx),%rsi
	movl	%edx,%ecx
	andl	$7,%ecx
	rep
	movsb
	subq	$7,%rdi			# The last 8 bytes.
	subq	$7,%rsi
	movq	%rdx,%rcx
	shrq	$3,%rcx
	rep
	movsq
	cld
	ret
#else
memmove:
	pushl	%ebp
	movl	%esp,%ebp
	pushl	%esi
	pushl	%edi
	movl	8(%ebp),%edi
	movl	12(%ebp),%esi
	movl	16(%ebp),%ecx
	jecxz	L2

	cmpl	%esi,%edi
	jb	L3

	call    __movedata_rev
	jmp     L2
L3:
	call    __movedata

L2:
	cld
	popl	%edi
	popl	%esi
	movl	8(%ebp),%eax
	leave
	ret
#endif

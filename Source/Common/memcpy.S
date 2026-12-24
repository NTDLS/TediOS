	.file "memcpy.s"
	.text
	.balign	16,,7
	.globl	memcpy
	.type	memcpy, @function

# void *memcpy(void *pTo (%rdi), const void *pFrom (%rsi), size_t uBytes (%rdx))
# The CPU needs a long time to start a "rep", so only large blocks use it. The kernel uses this too, so there is no SSE here.
# What is left at the end is copied as the last 8 or 16 bytes of the block, also when some of them have been copied already. They
# are read before anything is written: memmove() uses this for blocks that overlap, when the target is before the source.
memcpy:
	movq	%rdi,%rax
	cmpq	$16,%rdx
	jae	From16
	cmpq	$8,%rdx
	jae	From8
	cmpq	$4,%rdx
	jae	From4
	testq	%rdx,%rdx
	jz	Done
	movzbl	(%rsi),%ecx		# 1 to 3 bytes: the first, the middle and the last.
	movzbl	-1(%rsi,%rdx),%r8d
	movq	%rdx,%r10
	shrq	$1,%r10
	movzbl	(%rsi,%r10),%r9d
	movb	%cl,(%rdi)
	movb	%r9b,(%rdi,%r10)
	movb	%r8b,-1(%rdi,%rdx)
Done:
	ret
From4:
	movl	(%rsi),%ecx
	movl	-4(%rsi,%rdx),%r8d
	movl	%ecx,(%rdi)
	movl	%r8d,-4(%rdi,%rdx)
	ret
From8:
	movq	(%rsi),%rcx
	movq	-8(%rsi,%rdx),%r8
	movq	%rcx,(%rdi)
	movq	%r8,-8(%rdi,%rdx)
	ret
From16:
	movq	-16(%rsi,%rdx),%r8	# The last 16 bytes.
	movq	-8(%rsi,%rdx),%r9
	leaq	-16(%rdi,%rdx),%r10	# And where they go.
	cmpq	$256,%rdx
	jae	Large
Next16:
	movq	(%rsi),%rcx
	movq	8(%rsi),%r11
	movq	%rcx,(%rdi)
	movq	%r11,8(%rdi)
	addq	$16,%rsi
	addq	$16,%rdi
	cmpq	%r10,%rdi
	jb	Next16
	movq	%r8,(%r10)
	movq	%r9,8(%r10)
	ret
Large:
	movq	%rdx,%rcx
	shrq	$3,%rcx
	rep
	movsq
	movq	%r9,8(%r10)
	ret

	.file "memmove.s"
	.text
	.balign	16,,7
	.globl	memmove
	.type	memmove, @function

# void *memmove(void *pTo (%rdi), const void *pFrom (%rsi), size_t uBytes (%rdx))
# Copies from the end if the start of the target is in the source, otherwise it is memcpy(). That one also does the blocks of less
# than 16 bytes: it reads all of such a block before it writes.
memmove:
	movq	%rdi,%rcx
	subq	%rsi,%rcx		# Negative becomes very large.
	cmpq	%rdx,%rcx
	jae	memcpy
	cmpq	$16,%rdx
	jb	memcpy
	movq	%rdi,%rax
	movq	(%rsi),%r8		# The first 16 bytes, they are written last.
	movq	8(%rsi),%r9
Next16:
	movq	-8(%rsi,%rdx),%rcx
	movq	-16(%rsi,%rdx),%r11
	movq	%rcx,-8(%rdi,%rdx)
	movq	%r11,-16(%rdi,%rdx)
	subq	$16,%rdx
	cmpq	$16,%rdx
	ja	Next16
	movq	%r8,(%rdi)
	movq	%r9,8(%rdi)
	ret

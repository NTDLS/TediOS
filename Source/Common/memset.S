	.file "memset.s"
	.text
	.balign	16,,7
	.globl	memset
	.type	memset, @function

# void *memset(void *pTo (%rdi), int iByte (%esi), size_t uBytes (%rdx))
# Like memcpy(): "rep" only for large blocks, and the end is written as the last 8 or 16 bytes of the block.
memset:
	movq	%rdi,%r8
	movzbl	%sil,%eax
	movabsq	$0x0101010101010101,%rcx
	imulq	%rcx,%rax		# The byte 8 times.
	cmpq	$16,%rdx
	jae	From16
	cmpq	$8,%rdx
	jae	From8
	cmpq	$4,%rdx
	jae	From4
	testq	%rdx,%rdx
	jz	Done
	movb	%al,(%rdi)		# 1 to 3 bytes: the first, the last and the middle.
	movb	%al,-1(%rdi,%rdx)
	shrq	$1,%rdx
	movb	%al,(%rdi,%rdx)
Done:
	movq	%r8,%rax
	ret
From4:
	movl	%eax,(%rdi)
	movl	%eax,-4(%rdi,%rdx)
	movq	%r8,%rax
	ret
From8:
	movq	%rax,(%rdi)
	movq	%rax,-8(%rdi,%rdx)
	movq	%r8,%rax
	ret
From16:
	leaq	-16(%rdi,%rdx),%r10	# The last 16 bytes.
	cmpq	$256,%rdx
	jae	Large
Next16:
	movq	%rax,(%rdi)
	movq	%rax,8(%rdi)
	addq	$16,%rdi
	cmpq	%r10,%rdi
	jb	Next16
	movq	%rax,(%r10)
	movq	%rax,8(%r10)
	movq	%r8,%rax
	ret
Large:
	movq	%rdx,%rcx
	shrq	$3,%rcx
	rep
	stosq
	movq	%rax,8(%r10)
	movq	%r8,%rax
	ret

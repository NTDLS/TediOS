# setjmp() and longjmp(), see setjmp.h. They save and restore what a function has to keep for its caller.
	.text
	.globl	setjmp
	.globl	longjmp
	.type	setjmp, @function
	.type	longjmp, @function

# int setjmp(jmp_buf Place (%rdi))
setjmp:
	movq	%rbx,0(%rdi)
	movq	%rbp,8(%rdi)
	movq	%r12,16(%rdi)
	movq	%r13,24(%rdi)
	movq	%r14,32(%rdi)
	movq	%r15,40(%rdi)
	leaq	8(%rsp),%rax		# The stack as it is after the return.
	movq	%rax,48(%rdi)
	movq	(%rsp),%rax		# The return address.
	movq	%rax,56(%rdi)
	xorl	%eax,%eax
	ret

# void longjmp(jmp_buf Place (%rdi), int iValue (%esi))
longjmp:
	movl	%esi,%eax
	testl	%eax,%eax
	jnz	1f
	incl	%eax			# 0 would look like the first return of setjmp().
1:
	movq	0(%rdi),%rbx
	movq	8(%rdi),%rbp
	movq	16(%rdi),%r12
	movq	24(%rdi),%r13
	movq	32(%rdi),%r14
	movq	40(%rdi),%r15
	movq	48(%rdi),%rsp
	jmp	*56(%rdi)

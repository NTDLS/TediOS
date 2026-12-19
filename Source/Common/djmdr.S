#ifndef __x86_64__ /* memcpy.S and memmove.S do this by themselves in 64-bit code. */
# This routine moves %ecx bytes from %ds:%esi to %es:%edi.  It clobbers
# %eax, %ecx, %esi, %edi, and eflags. 

	.file "djmdr.s"
	.text
	.balign 16,,7
	.globl __movedata_rev
__movedata_rev:
	std
	# Add the counter to the index
	addl	%ecx,%edi
	addl	%ecx,%esi
	decl	%esi
	decl	%edi

	cmpl	$15,%ecx
	jle	small_move
	jmp	mod_4_check
	
	# Transfer bytes until either %esi or %edi is aligned % 3
align_mod_4:	
	movsb
	decl	%ecx
mod_4_check:
	movl	%esi,%eax
	andl	$3,%eax
	cmpl	$3,%eax
	jz big_move
	movl	%edi,%eax
	andl	$3,%eax
	cmpl	$3,%eax
	jnz	align_mod_4

big_move:
	movb	%cl,%al	 # We will store leftover count in %al
	shrl	$2,%ecx
	andb	$3,%al
	# Now retrocess the index 3 positions
	subl	$3,%edi
	subl	$3,%esi
	rep
	movsl

	# %ecx known to be zero here, so insert the leftover count in %al
	movb	%al,%cl

	# advance the index by 3
	addl	$3,%edi
	addl	$3,%esi

small_move:
	rep
	movsb
	ret
#endif

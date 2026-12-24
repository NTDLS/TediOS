/* Generated automatically by the program `genmatch' from
   a IL pattern matching and simplification description.  */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-function"

#include "gimple-match-auto.h"

bool
gimple_negate_expr_p (tree t, tree (*valueize)(tree) ATTRIBUTE_UNUSED)
{
  const tree type = TREE_TYPE (t);
  const bool debug_dump = dump_file && (dump_flags & TDF_FOLDING);
  switch (TREE_CODE (t))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, t))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case NEGATE_EXPR:
	        {
		  tree _p0 = gimple_assign_rhs1 (_a1);
		  _p0 = do_valueize (valueize, _p0);
		  {
		    tree captures[1] ATTRIBUTE_UNUSED = { _p0 };
		    if (!TYPE_OVERFLOW_SANITIZED (type)
)
		      {
			{
			  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 15, __FILE__, __LINE__, false);
			  return true;
			}
		      }
		  }
	          break;
	        }
	      case MINUS_EXPR:
	        {
		  tree _p0 = gimple_assign_rhs1 (_a1);
		  _p0 = do_valueize (valueize, _p0);
		  tree _p1 = gimple_assign_rhs2 (_a1);
		  _p1 = do_valueize (valueize, _p1);
		  {
		    tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
		    if ((ANY_INTEGRAL_TYPE_P (type) && TYPE_OVERFLOW_WRAPS (type))
 || (FLOAT_TYPE_P (type)
 && !HONOR_SIGN_DEPENDENT_ROUNDING (type)
 && !HONOR_SIGNED_ZEROS (type))
)
		      {
			{
			  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 16, __FILE__, __LINE__, false);
			  return true;
			}
		      }
		  }
	          break;
	        }
	      default:;
	      }
        }
      break;
    case INTEGER_CST:
      {
	{
	  if ((INTEGRAL_TYPE_P (type)
 && TYPE_UNSIGNED (type))
 || (!TYPE_OVERFLOW_SANITIZED (type)
 && may_negate_without_overflow_p (t))
)
	    {
	      {
		if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 17, __FILE__, __LINE__, false);
		return true;
	      }
	    }
	}
        break;
      }
    case FIXED_CST:
      {
	{
	  {
	    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 18, __FILE__, __LINE__, false);
	    return true;
	  }
	}
        break;
      }
    case REAL_CST:
      {
	{
	  if (REAL_VALUE_NEGATIVE (TREE_REAL_CST (t))
)
	    {
	      {
		if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 19, __FILE__, __LINE__, false);
		return true;
	      }
	    }
	}
        break;
      }
    case VECTOR_CST:
      {
	{
	  if (FLOAT_TYPE_P (TREE_TYPE (type)) || TYPE_OVERFLOW_WRAPS (type)
)
	    {
	      {
		if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 20, __FILE__, __LINE__, false);
		return true;
	      }
	    }
	}
        break;
      }
    default:;
    }
  return false;
}

bool
gimple_signed_integer_sat_add (tree t, tree *res_ops, tree (*valueize)(tree) ATTRIBUTE_UNUSED)
{
  const tree type = TREE_TYPE (t);
  const bool debug_dump = dump_file && (dump_flags & TDF_FOLDING);
  switch (TREE_CODE (t))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, t))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case COND_EXPR:
	        {
		  tree _p0 = gimple_assign_rhs1 (_a1);
		  _p0 = do_valueize (valueize, _p0);
		  tree _p1 = gimple_assign_rhs2 (_a1);
		  _p1 = do_valueize (valueize, _p1);
		  tree _p2 = gimple_assign_rhs3 (_a1);
		  _p2 = do_valueize (valueize, _p2);
		  switch (TREE_CODE (_p0))
		    {
		    case SSA_NAME:
		      if (gimple *_d2 = get_def (valueize, _p0))
		        {
			  if (gassign *_a2 = dyn_cast <gassign *> (_d2))
			    switch (gimple_assign_rhs_code (_a2))
			      {
			      case LT_EXPR:
			        {
				  tree _q20 = gimple_assign_rhs1 (_a2);
				  _q20 = do_valueize (valueize, _q20);
				  tree _q21 = gimple_assign_rhs2 (_a2);
				  _q21 = do_valueize (valueize, _q21);
				  switch (TREE_CODE (_q20))
				    {
				    case SSA_NAME:
				      if (gimple *_d3 = get_def (valueize, _q20))
				        {
					  if (gassign *_a3 = dyn_cast <gassign *> (_d3))
					    switch (gimple_assign_rhs_code (_a3))
					      {
					      case BIT_AND_EXPR:
					        {
						  tree _q30 = gimple_assign_rhs1 (_a3);
						  _q30 = do_valueize (valueize, _q30);
						  tree _q31 = gimple_assign_rhs2 (_a3);
						  _q31 = do_valueize (valueize, _q31);
						  if (tree_swap_operands_p (_q30, _q31))
						    std::swap (_q30, _q31);
						  switch (TREE_CODE (_q30))
						    {
						    case SSA_NAME:
						      if (gimple *_d4 = get_def (valueize, _q30))
						        {
							  if (gassign *_a4 = dyn_cast <gassign *> (_d4))
							    switch (gimple_assign_rhs_code (_a4))
							      {
							      case BIT_XOR_EXPR:
							        {
								  tree _q40 = gimple_assign_rhs1 (_a4);
								  _q40 = do_valueize (valueize, _q40);
								  tree _q41 = gimple_assign_rhs2 (_a4);
								  _q41 = do_valueize (valueize, _q41);
								  if (tree_swap_operands_p (_q40, _q41))
								    std::swap (_q40, _q41);
								  {
								    tree _q41_pops[1];
								    if (gimple_nop_convert (_q41, _q41_pops, valueize))
								      {
									tree _q60 = _q41_pops[0];
									switch (TREE_CODE (_q60))
									  {
									  case SSA_NAME:
									    if (gimple *_d5 = get_def (valueize, _q60))
									      {
										if (gassign *_a5 = dyn_cast <gassign *> (_d5))
										  switch (gimple_assign_rhs_code (_a5))
										    {
										    case PLUS_EXPR:
										      {
											tree _q70 = gimple_assign_rhs1 (_a5);
											_q70 = do_valueize (valueize, _q70);
											tree _q71 = gimple_assign_rhs2 (_a5);
											_q71 = do_valueize (valueize, _q71);
											if (tree_swap_operands_p (_q70, _q71))
											  std::swap (_q70, _q71);
											{
											  tree _q70_pops[1];
											  if (gimple_nop_convert (_q70, _q70_pops, valueize))
											    {
											      tree _q80 = _q70_pops[0];
											      if ((_q80 == _q40 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q40, 0) && types_match (_q80, _q40)))
												{
												  {
												    tree _q71_pops[1];
												    if (gimple_nop_convert (_q71, _q71_pops, valueize))
												      {
													tree _q100 = _q71_pops[0];
													switch (TREE_CODE (_q31))
													  {
													  case SSA_NAME:
													    if (gimple *_d6 = get_def (valueize, _q31))
													      {
														if (gassign *_a6 = dyn_cast <gassign *> (_d6))
														  switch (gimple_assign_rhs_code (_a6))
														    {
														    case BIT_NOT_EXPR:
														      {
															tree _q120 = gimple_assign_rhs1 (_a6);
															_q120 = do_valueize (valueize, _q120);
															switch (TREE_CODE (_q120))
															  {
															  case SSA_NAME:
															    if (gimple *_d7 = get_def (valueize, _q120))
															      {
																if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																  switch (gimple_assign_rhs_code (_a7))
																    {
																    case BIT_XOR_EXPR:
																      {
																	tree _q130 = gimple_assign_rhs1 (_a7);
																	_q130 = do_valueize (valueize, _q130);
																	tree _q131 = gimple_assign_rhs2 (_a7);
																	_q131 = do_valueize (valueize, _q131);
																	if (tree_swap_operands_p (_q130, _q131))
																	  std::swap (_q130, _q131);
																	if ((_q130 == _q40 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q40, 0) && types_match (_q130, _q40)))
																	  {
																	    if ((_q131 == _q100 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q100, 0) && types_match (_q131, _q100)))
																	      {
																		if (integer_zerop (_q21))
																		  {
																		    {
																		      tree _p1_pops[1];
																		      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		        {
																			  tree _q170 = _p1_pops[0];
																			  if ((_q170 == _q40 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q40, 0) && types_match (_q170, _q40)))
																			    {
																			      if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																				{
																				  {
																				    tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																				    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				      {
																					{
																					  res_ops[0] = captures[0];
																					  res_ops[1] = captures[1];
																					  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					  return true;
																					}
																				      }
																				  }
																			        }
																			    }
																		        }
																		    }
																		  }
																	      }
																	  }
																	if ((_q130 == _q100 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q100, 0) && types_match (_q130, _q100)))
																	  {
																	    if ((_q131 == _q40 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q40, 0) && types_match (_q131, _q40)))
																	      {
																		if (integer_zerop (_q21))
																		  {
																		    {
																		      tree _p1_pops[1];
																		      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		        {
																			  tree _q170 = _p1_pops[0];
																			  if ((_q170 == _q40 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q40, 0) && types_match (_q170, _q40)))
																			    {
																			      if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																				{
																				  {
																				    tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																				    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				      {
																					{
																					  res_ops[0] = captures[0];
																					  res_ops[1] = captures[1];
																					  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					  return true;
																					}
																				      }
																				  }
																			        }
																			    }
																		        }
																		    }
																		  }
																	      }
																	  }
																        break;
																      }
																    default:;
																    }
															      }
															    break;
														          default:;
														          }
														        break;
														      }
														    default:;
														    }
													      }
													    break;
												          default:;
												          }
												      }
												  }
											        }
											    }
											}
										        break;
										      }
										    default:;
										    }
									      }
									    break;
								          default:;
								          }
								      }
								  }
								  {
								    tree _q40_pops[1];
								    if (gimple_nop_convert (_q40, _q40_pops, valueize))
								      {
									tree _q50 = _q40_pops[0];
									switch (TREE_CODE (_q50))
									  {
									  case SSA_NAME:
									    if (gimple *_d5 = get_def (valueize, _q50))
									      {
										if (gassign *_a5 = dyn_cast <gassign *> (_d5))
										  switch (gimple_assign_rhs_code (_a5))
										    {
										    case PLUS_EXPR:
										      {
											tree _q60 = gimple_assign_rhs1 (_a5);
											_q60 = do_valueize (valueize, _q60);
											tree _q61 = gimple_assign_rhs2 (_a5);
											_q61 = do_valueize (valueize, _q61);
											if (tree_swap_operands_p (_q60, _q61))
											  std::swap (_q60, _q61);
											{
											  tree _q60_pops[1];
											  if (gimple_nop_convert (_q60, _q60_pops, valueize))
											    {
											      tree _q70 = _q60_pops[0];
											      switch (TREE_CODE (_q61))
											        {
												case INTEGER_CST:
												  {
												    if ((_q41 == _q70 && ! TREE_SIDE_EFFECTS (_q41)) || (operand_equal_p (_q41, _q70, 0) && types_match (_q41, _q70)))
												      {
													switch (TREE_CODE (_q31))
													  {
													  case SSA_NAME:
													    if (gimple *_d6 = get_def (valueize, _q31))
													      {
														if (gassign *_a6 = dyn_cast <gassign *> (_d6))
														  switch (gimple_assign_rhs_code (_a6))
														    {
														    case BIT_XOR_EXPR:
														      {
															tree _q110 = gimple_assign_rhs1 (_a6);
															_q110 = do_valueize (valueize, _q110);
															tree _q111 = gimple_assign_rhs2 (_a6);
															_q111 = do_valueize (valueize, _q111);
															if (tree_swap_operands_p (_q110, _q111))
															  std::swap (_q110, _q111);
															if ((_q110 == _q70 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q70, 0) && types_match (_q110, _q70)))
															  {
															    switch (TREE_CODE (_q111))
															      {
															      case INTEGER_CST:
															        {
																  if (integer_zerop (_q21))
																    {
																      {
																	tree _p1_pops[1];
																	if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																	  {
																	    tree _q150 = _p1_pops[0];
																	    if ((_q150 == _q70 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q70, 0) && types_match (_q150, _q70)))
																	      {
																		if ((_p2 == _q40 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q40, 0) && types_match (_p2, _q40)))
																		  {
																		    {
																		      tree captures[4] ATTRIBUTE_UNUSED = { _q70, _q61, _q40, _q111 };
																		      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																			{
																			  if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			    {
																			      {
																				res_ops[0] = captures[0];
																				res_ops[1] = captures[1];
																				if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																				return true;
																			      }
																			    }
																			}
																		    }
																		  }
																	      }
																	  }
																      }
																    }
															          break;
															        }
															      default:;
															      }
															  }
															switch (TREE_CODE (_q110))
															  {
															  case INTEGER_CST:
															    {
															      if ((_q111 == _q70 && ! TREE_SIDE_EFFECTS (_q111)) || (operand_equal_p (_q111, _q70, 0) && types_match (_q111, _q70)))
																{
																  if (integer_zerop (_q21))
																    {
																      {
																	tree _p1_pops[1];
																	if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																	  {
																	    tree _q150 = _p1_pops[0];
																	    if ((_q150 == _q70 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q70, 0) && types_match (_q150, _q70)))
																	      {
																		if ((_p2 == _q40 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q40, 0) && types_match (_p2, _q40)))
																		  {
																		    {
																		      tree captures[4] ATTRIBUTE_UNUSED = { _q70, _q61, _q40, _q110 };
																		      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																			{
																			  if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			    {
																			      {
																				res_ops[0] = captures[0];
																				res_ops[1] = captures[1];
																				if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																				return true;
																			      }
																			    }
																			}
																		    }
																		  }
																	      }
																	  }
																      }
																    }
															        }
															      break;
															    }
														          default:;
														          }
														        break;
														      }
														    default:;
														    }
													      }
													    break;
												          default:;
												          }
												      }
												    break;
												  }
											        default:;
											        }
											    {
											      tree _q61_pops[1];
											      if (gimple_nop_convert (_q61, _q61_pops, valueize))
											        {
												  tree _q90 = _q61_pops[0];
												  if ((_q41 == _q70 && ! TREE_SIDE_EFFECTS (_q41)) || (operand_equal_p (_q41, _q70, 0) && types_match (_q41, _q70)))
												    {
												      switch (TREE_CODE (_q31))
												        {
													case SSA_NAME:
													  if (gimple *_d6 = get_def (valueize, _q31))
													    {
													      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
													        switch (gimple_assign_rhs_code (_a6))
														  {
														  case BIT_NOT_EXPR:
														    {
														      tree _q120 = gimple_assign_rhs1 (_a6);
														      _q120 = do_valueize (valueize, _q120);
														      switch (TREE_CODE (_q120))
														        {
															case SSA_NAME:
															  if (gimple *_d7 = get_def (valueize, _q120))
															    {
															      if (gassign *_a7 = dyn_cast <gassign *> (_d7))
															        switch (gimple_assign_rhs_code (_a7))
																  {
																  case BIT_XOR_EXPR:
																    {
																      tree _q130 = gimple_assign_rhs1 (_a7);
																      _q130 = do_valueize (valueize, _q130);
																      tree _q131 = gimple_assign_rhs2 (_a7);
																      _q131 = do_valueize (valueize, _q131);
																      if (tree_swap_operands_p (_q130, _q131))
																        std::swap (_q130, _q131);
																      if ((_q130 == _q70 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q70, 0) && types_match (_q130, _q70)))
																	{
																	  if ((_q131 == _q90 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q90, 0) && types_match (_q131, _q90)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  {
																		    tree _p1_pops[1];
																		    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		      {
																			tree _q170 = _p1_pops[0];
																			if ((_q170 == _q70 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q70, 0) && types_match (_q170, _q70)))
																			  {
																			    if ((_p2 == _q40 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q40, 0) && types_match (_p2, _q40)))
																			      {
																				{
																				  tree captures[3] ATTRIBUTE_UNUSED = { _q70, _q90, _q40 };
																				  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				    {
																				      {
																					res_ops[0] = captures[0];
																					res_ops[1] = captures[1];
																					if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					return true;
																				      }
																				    }
																				}
																			      }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																      if ((_q130 == _q90 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q90, 0) && types_match (_q130, _q90)))
																	{
																	  if ((_q131 == _q70 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q70, 0) && types_match (_q131, _q70)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  {
																		    tree _p1_pops[1];
																		    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		      {
																			tree _q170 = _p1_pops[0];
																			if ((_q170 == _q70 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q70, 0) && types_match (_q170, _q70)))
																			  {
																			    if ((_p2 == _q40 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q40, 0) && types_match (_p2, _q40)))
																			      {
																				{
																				  tree captures[3] ATTRIBUTE_UNUSED = { _q70, _q90, _q40 };
																				  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				    {
																				      {
																					res_ops[0] = captures[0];
																					res_ops[1] = captures[1];
																					if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					return true;
																				      }
																				    }
																				}
																			      }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																      break;
																    }
																  default:;
																  }
															    }
															  break;
														        default:;
														        }
														      break;
														    }
														  default:;
														  }
													    }
													  break;
												        default:;
												        }
												    }
											        }
											    }
											    }
											}
										        break;
										      }
										    default:;
										    }
									      }
									    break;
								          default:;
								          }
								      }
								  }
								  switch (TREE_CODE (_q41))
								    {
								    case INTEGER_CST:
								      {
									switch (TREE_CODE (_q31))
									  {
									  case SSA_NAME:
									    if (gimple *_d5 = get_def (valueize, _q31))
									      {
										if (gassign *_a5 = dyn_cast <gassign *> (_d5))
										  switch (gimple_assign_rhs_code (_a5))
										    {
										    case BIT_XOR_EXPR:
										      {
											tree _q70 = gimple_assign_rhs1 (_a5);
											_q70 = do_valueize (valueize, _q70);
											tree _q71 = gimple_assign_rhs2 (_a5);
											_q71 = do_valueize (valueize, _q71);
											if (tree_swap_operands_p (_q70, _q71))
											  std::swap (_q70, _q71);
											if ((_q70 == _q40 && ! TREE_SIDE_EFFECTS (_q70)) || (operand_equal_p (_q70, _q40, 0) && types_match (_q70, _q40)))
											  {
											    {
											      tree _q71_pops[1];
											      if (gimple_nop_convert (_q71, _q71_pops, valueize))
											        {
												  tree _q90 = _q71_pops[0];
												  switch (TREE_CODE (_q90))
												    {
												    case SSA_NAME:
												      if (gimple *_d6 = get_def (valueize, _q90))
												        {
													  if (gassign *_a6 = dyn_cast <gassign *> (_d6))
													    switch (gimple_assign_rhs_code (_a6))
													      {
													      case PLUS_EXPR:
													        {
														  tree _q100 = gimple_assign_rhs1 (_a6);
														  _q100 = do_valueize (valueize, _q100);
														  tree _q101 = gimple_assign_rhs2 (_a6);
														  _q101 = do_valueize (valueize, _q101);
														  if (tree_swap_operands_p (_q100, _q101))
														    std::swap (_q100, _q101);
														  {
														    tree _q100_pops[1];
														    if (gimple_nop_convert (_q100, _q100_pops, valueize))
														      {
															tree _q110 = _q100_pops[0];
															if ((_q110 == _q40 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q40, 0) && types_match (_q110, _q40)))
															  {
															    switch (TREE_CODE (_q101))
															      {
															      case INTEGER_CST:
															        {
																  if (integer_zerop (_q21))
																    {
																      {
																	tree _p1_pops[1];
																	if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																	  {
																	    tree _q150 = _p1_pops[0];
																	    if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																	      {
																		if ((_p2 == _q71 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q71, 0) && types_match (_p2, _q71)))
																		  {
																		    {
																		      tree captures[4] ATTRIBUTE_UNUSED = { _q40, _q101, _q71, _q41 };
																		      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																			{
																			  if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			    {
																			      {
																				res_ops[0] = captures[0];
																				res_ops[1] = captures[1];
																				if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																				return true;
																			      }
																			    }
																			}
																		    }
																		  }
																	      }
																	  }
																      }
																    }
															          break;
															        }
															      default:;
															      }
															  }
														      }
														  }
													          break;
													        }
													      default:;
													      }
												        }
												      break;
												    default:;
												    }
											        }
											    }
											  }
										        break;
										      }
										    default:;
										    }
									      }
									    break;
								          default:;
								          }
								        break;
								      }
								    default:;
								    }
								{
								  tree _q41_pops[1];
								  if (gimple_nop_convert (_q41, _q41_pops, valueize))
								    {
								      tree _q60 = _q41_pops[0];
								      switch (TREE_CODE (_q60))
								        {
									case SSA_NAME:
									  if (gimple *_d5 = get_def (valueize, _q60))
									    {
									      if (gassign *_a5 = dyn_cast <gassign *> (_d5))
									        switch (gimple_assign_rhs_code (_a5))
										  {
										  case PLUS_EXPR:
										    {
										      tree _q70 = gimple_assign_rhs1 (_a5);
										      _q70 = do_valueize (valueize, _q70);
										      tree _q71 = gimple_assign_rhs2 (_a5);
										      _q71 = do_valueize (valueize, _q71);
										      if (tree_swap_operands_p (_q70, _q71))
										        std::swap (_q70, _q71);
										      {
											tree _q70_pops[1];
											if (gimple_nop_convert (_q70, _q70_pops, valueize))
											  {
											    tree _q80 = _q70_pops[0];
											    if ((_q80 == _q40 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q40, 0) && types_match (_q80, _q40)))
											      {
												switch (TREE_CODE (_q71))
												  {
												  case INTEGER_CST:
												    {
												      switch (TREE_CODE (_q31))
												        {
													case SSA_NAME:
													  if (gimple *_d6 = get_def (valueize, _q31))
													    {
													      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
													        switch (gimple_assign_rhs_code (_a6))
														  {
														  case BIT_XOR_EXPR:
														    {
														      tree _q110 = gimple_assign_rhs1 (_a6);
														      _q110 = do_valueize (valueize, _q110);
														      tree _q111 = gimple_assign_rhs2 (_a6);
														      _q111 = do_valueize (valueize, _q111);
														      if (tree_swap_operands_p (_q110, _q111))
														        std::swap (_q110, _q111);
														      if ((_q110 == _q40 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q40, 0) && types_match (_q110, _q40)))
															{
															  switch (TREE_CODE (_q111))
															    {
															    case INTEGER_CST:
															      {
																if (integer_zerop (_q21))
																  {
																    {
																      tree _p1_pops[1];
																      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																        {
																	  tree _q150 = _p1_pops[0];
																	  if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																	    {
																	      if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																		{
																		  {
																		    tree captures[4] ATTRIBUTE_UNUSED = { _q40, _q71, _q41, _q111 };
																		    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																		      {
																			if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			  {
																			    {
																			      res_ops[0] = captures[0];
																			      res_ops[1] = captures[1];
																			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																			      return true;
																			    }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																  }
															        break;
															      }
															    default:;
															    }
														        }
														      switch (TREE_CODE (_q110))
														        {
															case INTEGER_CST:
															  {
															    if ((_q111 == _q40 && ! TREE_SIDE_EFFECTS (_q111)) || (operand_equal_p (_q111, _q40, 0) && types_match (_q111, _q40)))
															      {
																if (integer_zerop (_q21))
																  {
																    {
																      tree _p1_pops[1];
																      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																        {
																	  tree _q150 = _p1_pops[0];
																	  if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																	    {
																	      if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																		{
																		  {
																		    tree captures[4] ATTRIBUTE_UNUSED = { _q40, _q71, _q41, _q110 };
																		    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																		      {
																			if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			  {
																			    {
																			      res_ops[0] = captures[0];
																			      res_ops[1] = captures[1];
																			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																			      return true;
																			    }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																  }
															      }
															    break;
															  }
														        default:;
														        }
														      break;
														    }
														  default:;
														  }
													    }
													  break;
												        default:;
												        }
												      break;
												    }
											          default:;
											          }
											      }
											  }
										      }
										      break;
										    }
										  default:;
										  }
									    }
									  break;
								        default:;
								        }
								    }
								}
								  switch (TREE_CODE (_q40))
								    {
								    case INTEGER_CST:
								      {
									switch (TREE_CODE (_q31))
									  {
									  case SSA_NAME:
									    if (gimple *_d5 = get_def (valueize, _q31))
									      {
										if (gassign *_a5 = dyn_cast <gassign *> (_d5))
										  switch (gimple_assign_rhs_code (_a5))
										    {
										    case BIT_XOR_EXPR:
										      {
											tree _q70 = gimple_assign_rhs1 (_a5);
											_q70 = do_valueize (valueize, _q70);
											tree _q71 = gimple_assign_rhs2 (_a5);
											_q71 = do_valueize (valueize, _q71);
											if (tree_swap_operands_p (_q70, _q71))
											  std::swap (_q70, _q71);
											if ((_q70 == _q41 && ! TREE_SIDE_EFFECTS (_q70)) || (operand_equal_p (_q70, _q41, 0) && types_match (_q70, _q41)))
											  {
											    {
											      tree _q71_pops[1];
											      if (gimple_nop_convert (_q71, _q71_pops, valueize))
											        {
												  tree _q90 = _q71_pops[0];
												  switch (TREE_CODE (_q90))
												    {
												    case SSA_NAME:
												      if (gimple *_d6 = get_def (valueize, _q90))
												        {
													  if (gassign *_a6 = dyn_cast <gassign *> (_d6))
													    switch (gimple_assign_rhs_code (_a6))
													      {
													      case PLUS_EXPR:
													        {
														  tree _q100 = gimple_assign_rhs1 (_a6);
														  _q100 = do_valueize (valueize, _q100);
														  tree _q101 = gimple_assign_rhs2 (_a6);
														  _q101 = do_valueize (valueize, _q101);
														  if (tree_swap_operands_p (_q100, _q101))
														    std::swap (_q100, _q101);
														  {
														    tree _q100_pops[1];
														    if (gimple_nop_convert (_q100, _q100_pops, valueize))
														      {
															tree _q110 = _q100_pops[0];
															if ((_q110 == _q41 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q41, 0) && types_match (_q110, _q41)))
															  {
															    switch (TREE_CODE (_q101))
															      {
															      case INTEGER_CST:
															        {
																  if (integer_zerop (_q21))
																    {
																      {
																	tree _p1_pops[1];
																	if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																	  {
																	    tree _q150 = _p1_pops[0];
																	    if ((_q150 == _q41 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q41, 0) && types_match (_q150, _q41)))
																	      {
																		if ((_p2 == _q71 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q71, 0) && types_match (_p2, _q71)))
																		  {
																		    {
																		      tree captures[4] ATTRIBUTE_UNUSED = { _q41, _q101, _q71, _q40 };
																		      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																			{
																			  if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			    {
																			      {
																				res_ops[0] = captures[0];
																				res_ops[1] = captures[1];
																				if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																				return true;
																			      }
																			    }
																			}
																		    }
																		  }
																	      }
																	  }
																      }
																    }
															          break;
															        }
															      default:;
															      }
															  }
														      }
														  }
													          break;
													        }
													      default:;
													      }
												        }
												      break;
												    default:;
												    }
											        }
											    }
											  }
											{
											  tree _q70_pops[1];
											  if (gimple_nop_convert (_q70, _q70_pops, valueize))
											    {
											      tree _q80 = _q70_pops[0];
											      switch (TREE_CODE (_q80))
											        {
												case SSA_NAME:
												  if (gimple *_d6 = get_def (valueize, _q80))
												    {
												      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
												        switch (gimple_assign_rhs_code (_a6))
													  {
													  case PLUS_EXPR:
													    {
													      tree _q90 = gimple_assign_rhs1 (_a6);
													      _q90 = do_valueize (valueize, _q90);
													      tree _q91 = gimple_assign_rhs2 (_a6);
													      _q91 = do_valueize (valueize, _q91);
													      if (tree_swap_operands_p (_q90, _q91))
													        std::swap (_q90, _q91);
													      {
														tree _q90_pops[1];
														if (gimple_nop_convert (_q90, _q90_pops, valueize))
														  {
														    tree _q100 = _q90_pops[0];
														    if ((_q100 == _q41 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q41, 0) && types_match (_q100, _q41)))
														      {
															switch (TREE_CODE (_q91))
															  {
															  case INTEGER_CST:
															    {
															      if ((_q71 == _q41 && ! TREE_SIDE_EFFECTS (_q71)) || (operand_equal_p (_q71, _q41, 0) && types_match (_q71, _q41)))
																{
																  if (integer_zerop (_q21))
																    {
																      {
																	tree _p1_pops[1];
																	if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																	  {
																	    tree _q150 = _p1_pops[0];
																	    if ((_q150 == _q41 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q41, 0) && types_match (_q150, _q41)))
																	      {
																		if ((_p2 == _q70 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q70, 0) && types_match (_p2, _q70)))
																		  {
																		    {
																		      tree captures[4] ATTRIBUTE_UNUSED = { _q41, _q91, _q70, _q40 };
																		      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																			{
																			  if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			    {
																			      {
																				res_ops[0] = captures[0];
																				res_ops[1] = captures[1];
																				if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																				return true;
																			      }
																			    }
																			}
																		    }
																		  }
																	      }
																	  }
																      }
																    }
															        }
															      break;
															    }
														          default:;
														          }
														      }
														  }
													      }
													      break;
													    }
													  default:;
													  }
												    }
												  break;
											        default:;
											        }
											    }
											}
										        break;
										      }
										    default:;
										    }
									      }
									    break;
								          default:;
								          }
								        break;
								      }
								    default:;
								    }
								  switch (TREE_CODE (_q41))
								    {
								    case INTEGER_CST:
								      {
									switch (TREE_CODE (_q31))
									  {
									  case SSA_NAME:
									    if (gimple *_d5 = get_def (valueize, _q31))
									      {
										if (gassign *_a5 = dyn_cast <gassign *> (_d5))
										  switch (gimple_assign_rhs_code (_a5))
										    {
										    case BIT_XOR_EXPR:
										      {
											tree _q70 = gimple_assign_rhs1 (_a5);
											_q70 = do_valueize (valueize, _q70);
											tree _q71 = gimple_assign_rhs2 (_a5);
											_q71 = do_valueize (valueize, _q71);
											if (tree_swap_operands_p (_q70, _q71))
											  std::swap (_q70, _q71);
											{
											  tree _q70_pops[1];
											  if (gimple_nop_convert (_q70, _q70_pops, valueize))
											    {
											      tree _q80 = _q70_pops[0];
											      switch (TREE_CODE (_q80))
											        {
												case SSA_NAME:
												  if (gimple *_d6 = get_def (valueize, _q80))
												    {
												      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
												        switch (gimple_assign_rhs_code (_a6))
													  {
													  case PLUS_EXPR:
													    {
													      tree _q90 = gimple_assign_rhs1 (_a6);
													      _q90 = do_valueize (valueize, _q90);
													      tree _q91 = gimple_assign_rhs2 (_a6);
													      _q91 = do_valueize (valueize, _q91);
													      if (tree_swap_operands_p (_q90, _q91))
													        std::swap (_q90, _q91);
													      {
														tree _q90_pops[1];
														if (gimple_nop_convert (_q90, _q90_pops, valueize))
														  {
														    tree _q100 = _q90_pops[0];
														    if ((_q100 == _q40 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q40, 0) && types_match (_q100, _q40)))
														      {
															switch (TREE_CODE (_q91))
															  {
															  case INTEGER_CST:
															    {
															      if ((_q71 == _q40 && ! TREE_SIDE_EFFECTS (_q71)) || (operand_equal_p (_q71, _q40, 0) && types_match (_q71, _q40)))
																{
																  if (integer_zerop (_q21))
																    {
																      {
																	tree _p1_pops[1];
																	if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																	  {
																	    tree _q150 = _p1_pops[0];
																	    if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																	      {
																		if ((_p2 == _q70 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q70, 0) && types_match (_p2, _q70)))
																		  {
																		    {
																		      tree captures[4] ATTRIBUTE_UNUSED = { _q40, _q91, _q70, _q41 };
																		      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																			{
																			  if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			    {
																			      {
																				res_ops[0] = captures[0];
																				res_ops[1] = captures[1];
																				if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																				return true;
																			      }
																			    }
																			}
																		    }
																		  }
																	      }
																	  }
																      }
																    }
															        }
															      break;
															    }
														          default:;
														          }
														      }
														  }
													      }
													      break;
													    }
													  default:;
													  }
												    }
												  break;
											        default:;
											        }
											    }
											}
										        break;
										      }
										    default:;
										    }
									      }
									    break;
								          default:;
								          }
								        break;
								      }
								    default:;
								    }
							          break;
							        }
							      case BIT_NOT_EXPR:
							        {
								  tree _q40 = gimple_assign_rhs1 (_a4);
								  _q40 = do_valueize (valueize, _q40);
								  switch (TREE_CODE (_q40))
								    {
								    case SSA_NAME:
								      if (gimple *_d5 = get_def (valueize, _q40))
								        {
									  if (gassign *_a5 = dyn_cast <gassign *> (_d5))
									    switch (gimple_assign_rhs_code (_a5))
									      {
									      case BIT_XOR_EXPR:
									        {
										  tree _q50 = gimple_assign_rhs1 (_a5);
										  _q50 = do_valueize (valueize, _q50);
										  tree _q51 = gimple_assign_rhs2 (_a5);
										  _q51 = do_valueize (valueize, _q51);
										  if (tree_swap_operands_p (_q50, _q51))
										    std::swap (_q50, _q51);
										  switch (TREE_CODE (_q31))
										    {
										    case SSA_NAME:
										      if (gimple *_d6 = get_def (valueize, _q31))
										        {
											  if (gassign *_a6 = dyn_cast <gassign *> (_d6))
											    switch (gimple_assign_rhs_code (_a6))
											      {
											      case BIT_XOR_EXPR:
											        {
												  tree _q80 = gimple_assign_rhs1 (_a6);
												  _q80 = do_valueize (valueize, _q80);
												  tree _q81 = gimple_assign_rhs2 (_a6);
												  _q81 = do_valueize (valueize, _q81);
												  if (tree_swap_operands_p (_q80, _q81))
												    std::swap (_q80, _q81);
												  if ((_q80 == _q50 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q50, 0) && types_match (_q80, _q50)))
												    {
												      {
													tree _q81_pops[1];
													if (gimple_nop_convert (_q81, _q81_pops, valueize))
													  {
													    tree _q100 = _q81_pops[0];
													    switch (TREE_CODE (_q100))
													      {
													      case SSA_NAME:
													        if (gimple *_d7 = get_def (valueize, _q100))
													          {
														    if (gassign *_a7 = dyn_cast <gassign *> (_d7))
														      switch (gimple_assign_rhs_code (_a7))
															{
															case PLUS_EXPR:
															  {
															    tree _q110 = gimple_assign_rhs1 (_a7);
															    _q110 = do_valueize (valueize, _q110);
															    tree _q111 = gimple_assign_rhs2 (_a7);
															    _q111 = do_valueize (valueize, _q111);
															    if (tree_swap_operands_p (_q110, _q111))
															      std::swap (_q110, _q111);
															    {
															      tree _q110_pops[1];
															      if (gimple_nop_convert (_q110, _q110_pops, valueize))
															        {
																  tree _q120 = _q110_pops[0];
																  if ((_q120 == _q50 && ! TREE_SIDE_EFFECTS (_q120)) || (operand_equal_p (_q120, _q50, 0) && types_match (_q120, _q50)))
																    {
																      {
																	tree _q111_pops[1];
																	if (gimple_nop_convert (_q111, _q111_pops, valueize))
																	  {
																	    tree _q140 = _q111_pops[0];
																	    if ((_q140 == _q51 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q51, 0) && types_match (_q140, _q51)))
																	      {
																		if (integer_zerop (_q21))
																		  {
																		    {
																		      tree _p1_pops[1];
																		      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		        {
																			  tree _q170 = _p1_pops[0];
																			  if ((_q170 == _q50 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q50, 0) && types_match (_q170, _q50)))
																			    {
																			      if ((_p2 == _q81 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q81, 0) && types_match (_p2, _q81)))
																				{
																				  {
																				    tree captures[3] ATTRIBUTE_UNUSED = { _q50, _q51, _q81 };
																				    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				      {
																					{
																					  res_ops[0] = captures[0];
																					  res_ops[1] = captures[1];
																					  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					  return true;
																					}
																				      }
																				  }
																			        }
																			    }
																		        }
																		    }
																		  }
																	      }
																	  }
																      }
																    }
															        }
															    }
															    break;
															  }
															default:;
															}
													          }
													        break;
													      default:;
													      }
													  }
												      }
												    }
												  if ((_q80 == _q51 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q51, 0) && types_match (_q80, _q51)))
												    {
												      {
													tree _q81_pops[1];
													if (gimple_nop_convert (_q81, _q81_pops, valueize))
													  {
													    tree _q100 = _q81_pops[0];
													    switch (TREE_CODE (_q100))
													      {
													      case SSA_NAME:
													        if (gimple *_d7 = get_def (valueize, _q100))
													          {
														    if (gassign *_a7 = dyn_cast <gassign *> (_d7))
														      switch (gimple_assign_rhs_code (_a7))
															{
															case PLUS_EXPR:
															  {
															    tree _q110 = gimple_assign_rhs1 (_a7);
															    _q110 = do_valueize (valueize, _q110);
															    tree _q111 = gimple_assign_rhs2 (_a7);
															    _q111 = do_valueize (valueize, _q111);
															    if (tree_swap_operands_p (_q110, _q111))
															      std::swap (_q110, _q111);
															    {
															      tree _q110_pops[1];
															      if (gimple_nop_convert (_q110, _q110_pops, valueize))
															        {
																  tree _q120 = _q110_pops[0];
																  if ((_q120 == _q51 && ! TREE_SIDE_EFFECTS (_q120)) || (operand_equal_p (_q120, _q51, 0) && types_match (_q120, _q51)))
																    {
																      {
																	tree _q111_pops[1];
																	if (gimple_nop_convert (_q111, _q111_pops, valueize))
																	  {
																	    tree _q140 = _q111_pops[0];
																	    if ((_q140 == _q50 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q50, 0) && types_match (_q140, _q50)))
																	      {
																		if (integer_zerop (_q21))
																		  {
																		    {
																		      tree _p1_pops[1];
																		      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		        {
																			  tree _q170 = _p1_pops[0];
																			  if ((_q170 == _q51 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q51, 0) && types_match (_q170, _q51)))
																			    {
																			      if ((_p2 == _q81 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q81, 0) && types_match (_p2, _q81)))
																				{
																				  {
																				    tree captures[3] ATTRIBUTE_UNUSED = { _q51, _q50, _q81 };
																				    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				      {
																					{
																					  res_ops[0] = captures[0];
																					  res_ops[1] = captures[1];
																					  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					  return true;
																					}
																				      }
																				  }
																			        }
																			    }
																		        }
																		    }
																		  }
																	      }
																	  }
																      }
																    }
															        }
															    }
															    break;
															  }
															default:;
															}
													          }
													        break;
													      default:;
													      }
													  }
												      }
												    }
												  {
												    tree _q80_pops[1];
												    if (gimple_nop_convert (_q80, _q80_pops, valueize))
												      {
													tree _q90 = _q80_pops[0];
													switch (TREE_CODE (_q90))
													  {
													  case SSA_NAME:
													    if (gimple *_d7 = get_def (valueize, _q90))
													      {
														if (gassign *_a7 = dyn_cast <gassign *> (_d7))
														  switch (gimple_assign_rhs_code (_a7))
														    {
														    case PLUS_EXPR:
														      {
															tree _q100 = gimple_assign_rhs1 (_a7);
															_q100 = do_valueize (valueize, _q100);
															tree _q101 = gimple_assign_rhs2 (_a7);
															_q101 = do_valueize (valueize, _q101);
															if (tree_swap_operands_p (_q100, _q101))
															  std::swap (_q100, _q101);
															{
															  tree _q100_pops[1];
															  if (gimple_nop_convert (_q100, _q100_pops, valueize))
															    {
															      tree _q110 = _q100_pops[0];
															      if ((_q110 == _q50 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q50, 0) && types_match (_q110, _q50)))
																{
																  {
																    tree _q101_pops[1];
																    if (gimple_nop_convert (_q101, _q101_pops, valueize))
																      {
																	tree _q130 = _q101_pops[0];
																	if ((_q130 == _q51 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q51, 0) && types_match (_q130, _q51)))
																	  {
																	    if ((_q81 == _q50 && ! TREE_SIDE_EFFECTS (_q81)) || (operand_equal_p (_q81, _q50, 0) && types_match (_q81, _q50)))
																	      {
																		if (integer_zerop (_q21))
																		  {
																		    {
																		      tree _p1_pops[1];
																		      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		        {
																			  tree _q170 = _p1_pops[0];
																			  if ((_q170 == _q50 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q50, 0) && types_match (_q170, _q50)))
																			    {
																			      if ((_p2 == _q80 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q80, 0) && types_match (_p2, _q80)))
																				{
																				  {
																				    tree captures[3] ATTRIBUTE_UNUSED = { _q50, _q51, _q80 };
																				    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				      {
																					{
																					  res_ops[0] = captures[0];
																					  res_ops[1] = captures[1];
																					  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					  return true;
																					}
																				      }
																				  }
																			        }
																			    }
																		        }
																		    }
																		  }
																	      }
																	  }
																      }
																  }
															        }
															      if ((_q110 == _q51 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q51, 0) && types_match (_q110, _q51)))
																{
																  {
																    tree _q101_pops[1];
																    if (gimple_nop_convert (_q101, _q101_pops, valueize))
																      {
																	tree _q130 = _q101_pops[0];
																	if ((_q130 == _q50 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q50, 0) && types_match (_q130, _q50)))
																	  {
																	    if ((_q81 == _q51 && ! TREE_SIDE_EFFECTS (_q81)) || (operand_equal_p (_q81, _q51, 0) && types_match (_q81, _q51)))
																	      {
																		if (integer_zerop (_q21))
																		  {
																		    {
																		      tree _p1_pops[1];
																		      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		        {
																			  tree _q170 = _p1_pops[0];
																			  if ((_q170 == _q51 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q51, 0) && types_match (_q170, _q51)))
																			    {
																			      if ((_p2 == _q80 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q80, 0) && types_match (_p2, _q80)))
																				{
																				  {
																				    tree captures[3] ATTRIBUTE_UNUSED = { _q51, _q50, _q80 };
																				    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				      {
																					{
																					  res_ops[0] = captures[0];
																					  res_ops[1] = captures[1];
																					  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					  return true;
																					}
																				      }
																				  }
																			        }
																			    }
																		        }
																		    }
																		  }
																	      }
																	  }
																      }
																  }
															        }
															    }
															}
														        break;
														      }
														    default:;
														    }
													      }
													    break;
												          default:;
												          }
												      }
												  }
											          break;
											        }
											      default:;
											      }
										        }
										      break;
										    default:;
										    }
									          break;
									        }
									      default:;
									      }
								        }
								      break;
								    default:;
								    }
							          break;
							        }
							      default:;
							      }
						        }
						      break;
						    default:;
						    }
					          break;
					        }
					      default:;
					      }
				        }
				      break;
				    default:;
				    }
			          break;
			        }
			      case GE_EXPR:
			        {
				  tree _q20 = gimple_assign_rhs1 (_a2);
				  _q20 = do_valueize (valueize, _q20);
				  tree _q21 = gimple_assign_rhs2 (_a2);
				  _q21 = do_valueize (valueize, _q21);
				  switch (TREE_CODE (_q20))
				    {
				    case SSA_NAME:
				      if (gimple *_d3 = get_def (valueize, _q20))
				        {
					  if (gassign *_a3 = dyn_cast <gassign *> (_d3))
					    switch (gimple_assign_rhs_code (_a3))
					      {
					      case BIT_AND_EXPR:
					        {
						  tree _q30 = gimple_assign_rhs1 (_a3);
						  _q30 = do_valueize (valueize, _q30);
						  tree _q31 = gimple_assign_rhs2 (_a3);
						  _q31 = do_valueize (valueize, _q31);
						  if (tree_swap_operands_p (_q30, _q31))
						    std::swap (_q30, _q31);
						  switch (TREE_CODE (_q30))
						    {
						    case SSA_NAME:
						      if (gimple *_d4 = get_def (valueize, _q30))
						        {
							  if (gassign *_a4 = dyn_cast <gassign *> (_d4))
							    switch (gimple_assign_rhs_code (_a4))
							      {
							      case BIT_XOR_EXPR:
							        {
								  tree _q40 = gimple_assign_rhs1 (_a4);
								  _q40 = do_valueize (valueize, _q40);
								  tree _q41 = gimple_assign_rhs2 (_a4);
								  _q41 = do_valueize (valueize, _q41);
								  if (tree_swap_operands_p (_q40, _q41))
								    std::swap (_q40, _q41);
								  {
								    tree _q41_pops[1];
								    if (gimple_nop_convert (_q41, _q41_pops, valueize))
								      {
									tree _q60 = _q41_pops[0];
									switch (TREE_CODE (_q60))
									  {
									  case SSA_NAME:
									    if (gimple *_d5 = get_def (valueize, _q60))
									      {
										if (gassign *_a5 = dyn_cast <gassign *> (_d5))
										  switch (gimple_assign_rhs_code (_a5))
										    {
										    case PLUS_EXPR:
										      {
											tree _q70 = gimple_assign_rhs1 (_a5);
											_q70 = do_valueize (valueize, _q70);
											tree _q71 = gimple_assign_rhs2 (_a5);
											_q71 = do_valueize (valueize, _q71);
											if (tree_swap_operands_p (_q70, _q71))
											  std::swap (_q70, _q71);
											{
											  tree _q70_pops[1];
											  if (gimple_nop_convert (_q70, _q70_pops, valueize))
											    {
											      tree _q80 = _q70_pops[0];
											      if ((_q80 == _q40 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q40, 0) && types_match (_q80, _q40)))
												{
												  {
												    tree _q71_pops[1];
												    if (gimple_nop_convert (_q71, _q71_pops, valueize))
												      {
													tree _q100 = _q71_pops[0];
													switch (TREE_CODE (_q31))
													  {
													  case SSA_NAME:
													    if (gimple *_d6 = get_def (valueize, _q31))
													      {
														if (gassign *_a6 = dyn_cast <gassign *> (_d6))
														  switch (gimple_assign_rhs_code (_a6))
														    {
														    case BIT_NOT_EXPR:
														      {
															tree _q120 = gimple_assign_rhs1 (_a6);
															_q120 = do_valueize (valueize, _q120);
															switch (TREE_CODE (_q120))
															  {
															  case SSA_NAME:
															    if (gimple *_d7 = get_def (valueize, _q120))
															      {
																if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																  switch (gimple_assign_rhs_code (_a7))
																    {
																    case BIT_XOR_EXPR:
																      {
																	tree _q130 = gimple_assign_rhs1 (_a7);
																	_q130 = do_valueize (valueize, _q130);
																	tree _q131 = gimple_assign_rhs2 (_a7);
																	_q131 = do_valueize (valueize, _q131);
																	if (tree_swap_operands_p (_q130, _q131))
																	  std::swap (_q130, _q131);
																	if ((_q130 == _q40 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q40, 0) && types_match (_q130, _q40)))
																	  {
																	    if ((_q131 == _q100 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q100, 0) && types_match (_q131, _q100)))
																	      {
																		if (integer_zerop (_q21))
																		  {
																		    if ((_p1 == _q41 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q41, 0) && types_match (_p1, _q41)))
																		      {
																			switch (TREE_CODE (_p2))
																			  {
																			  case SSA_NAME:
																			    if (gimple *_d8 = get_def (valueize, _p2))
																			      {
																				if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																				  switch (gimple_assign_rhs_code (_a8))
																				    {
																				    case BIT_XOR_EXPR:
																				      {
																					tree _q180 = gimple_assign_rhs1 (_a8);
																					_q180 = do_valueize (valueize, _q180);
																					tree _q181 = gimple_assign_rhs2 (_a8);
																					_q181 = do_valueize (valueize, _q181);
																					if (tree_swap_operands_p (_q180, _q181))
																					  std::swap (_q180, _q181);
																					switch (TREE_CODE (_q180))
																					  {
																					  case SSA_NAME:
																					    if (gimple *_d9 = get_def (valueize, _q180))
																					      {
																						if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																						  switch (gimple_assign_rhs_code (_a9))
																						    {
																						    case NEGATE_EXPR:
																						      {
																							tree _q190 = gimple_assign_rhs1 (_a9);
																							_q190 = do_valueize (valueize, _q190);
																							switch (TREE_CODE (_q190))
																							  {
																							  case SSA_NAME:
																							    if (gimple *_d10 = get_def (valueize, _q190))
																							      {
																								if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																								  switch (gimple_assign_rhs_code (_a10))
																								    {
																								    CASE_CONVERT:
																								      {
																									tree _q200 = gimple_assign_rhs1 (_a10);
																									_q200 = do_valueize (valueize, _q200);
																									switch (TREE_CODE (_q200))
																									  {
																									  case SSA_NAME:
																									    if (gimple *_d11 = get_def (valueize, _q200))
																									      {
																										if (gassign *_a11 = dyn_cast <gassign *> (_d11))
																										  switch (gimple_assign_rhs_code (_a11))
																										    {
																										    case LT_EXPR:
																										      {
																											tree _q210 = gimple_assign_rhs1 (_a11);
																											_q210 = do_valueize (valueize, _q210);
																											tree _q211 = gimple_assign_rhs2 (_a11);
																											_q211 = do_valueize (valueize, _q211);
																											if ((_q210 == _q40 && ! TREE_SIDE_EFFECTS (_q210)) || (operand_equal_p (_q210, _q40, 0) && types_match (_q210, _q40)))
																											  {
																											    if (integer_zerop (_q211))
																											      {
																												if (gimple_max_value (_q181, valueize))
																												  {
																												    {
																												      tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																												      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																													{
																													  {
																													    res_ops[0] = captures[0];
																													    res_ops[1] = captures[1];
																													    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													    return true;
																													  }
																													}
																												    }
																												  }
																											      }
																											  }
																										        break;
																										      }
																										    default:;
																										    }
																									      }
																									    break;
																								          default:;
																								          }
																								        break;
																								      }
																								    default:;
																								    }
																							      }
																							    break;
																						          default:;
																						          }
																						        break;
																						      }
																						    default:;
																						    }
																					      }
																					    break;
																				          default:;
																				          }
																				      if (gimple_max_value (_q180, valueize))
																					{
																					  switch (TREE_CODE (_q181))
																					    {
																					    case SSA_NAME:
																					      if (gimple *_d9 = get_def (valueize, _q181))
																					        {
																						  if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																						    switch (gimple_assign_rhs_code (_a9))
																						      {
																						      case NEGATE_EXPR:
																						        {
																							  tree _q200 = gimple_assign_rhs1 (_a9);
																							  _q200 = do_valueize (valueize, _q200);
																							  switch (TREE_CODE (_q200))
																							    {
																							    case SSA_NAME:
																							      if (gimple *_d10 = get_def (valueize, _q200))
																							        {
																								  if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																								    switch (gimple_assign_rhs_code (_a10))
																								      {
																								      CASE_CONVERT:
																								        {
																									  tree _q210 = gimple_assign_rhs1 (_a10);
																									  _q210 = do_valueize (valueize, _q210);
																									  switch (TREE_CODE (_q210))
																									    {
																									    case SSA_NAME:
																									      if (gimple *_d11 = get_def (valueize, _q210))
																									        {
																										  if (gassign *_a11 = dyn_cast <gassign *> (_d11))
																										    switch (gimple_assign_rhs_code (_a11))
																										      {
																										      case LT_EXPR:
																										        {
																											  tree _q220 = gimple_assign_rhs1 (_a11);
																											  _q220 = do_valueize (valueize, _q220);
																											  tree _q221 = gimple_assign_rhs2 (_a11);
																											  _q221 = do_valueize (valueize, _q221);
																											  if ((_q220 == _q40 && ! TREE_SIDE_EFFECTS (_q220)) || (operand_equal_p (_q220, _q40, 0) && types_match (_q220, _q40)))
																											    {
																											      if (integer_zerop (_q221))
																												{
																												  {
																												    tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																												    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												      {
																													{
																													  res_ops[0] = captures[0];
																													  res_ops[1] = captures[1];
																													  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													  return true;
																													}
																												      }
																												  }
																											        }
																											    }
																										          break;
																										        }
																										      default:;
																										      }
																									        }
																									      break;
																									    default:;
																									    }
																								          break;
																								        }
																								      default:;
																								      }
																							        }
																							      break;
																							    default:;
																							    }
																						          break;
																						        }
																						      default:;
																						      }
																					        }
																					      break;
																					    default:;
																					    }
																				        }
																				        break;
																				      }
																				    default:;
																				    }
																			      }
																			    break;
																		          default:;
																		          }
																		      }
																		  }
																	      }
																	  }
																	if ((_q130 == _q100 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q100, 0) && types_match (_q130, _q100)))
																	  {
																	    if ((_q131 == _q40 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q40, 0) && types_match (_q131, _q40)))
																	      {
																		if (integer_zerop (_q21))
																		  {
																		    if ((_p1 == _q41 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q41, 0) && types_match (_p1, _q41)))
																		      {
																			switch (TREE_CODE (_p2))
																			  {
																			  case SSA_NAME:
																			    if (gimple *_d8 = get_def (valueize, _p2))
																			      {
																				if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																				  switch (gimple_assign_rhs_code (_a8))
																				    {
																				    case BIT_XOR_EXPR:
																				      {
																					tree _q180 = gimple_assign_rhs1 (_a8);
																					_q180 = do_valueize (valueize, _q180);
																					tree _q181 = gimple_assign_rhs2 (_a8);
																					_q181 = do_valueize (valueize, _q181);
																					if (tree_swap_operands_p (_q180, _q181))
																					  std::swap (_q180, _q181);
																					switch (TREE_CODE (_q180))
																					  {
																					  case SSA_NAME:
																					    if (gimple *_d9 = get_def (valueize, _q180))
																					      {
																						if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																						  switch (gimple_assign_rhs_code (_a9))
																						    {
																						    case NEGATE_EXPR:
																						      {
																							tree _q190 = gimple_assign_rhs1 (_a9);
																							_q190 = do_valueize (valueize, _q190);
																							switch (TREE_CODE (_q190))
																							  {
																							  case SSA_NAME:
																							    if (gimple *_d10 = get_def (valueize, _q190))
																							      {
																								if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																								  switch (gimple_assign_rhs_code (_a10))
																								    {
																								    CASE_CONVERT:
																								      {
																									tree _q200 = gimple_assign_rhs1 (_a10);
																									_q200 = do_valueize (valueize, _q200);
																									switch (TREE_CODE (_q200))
																									  {
																									  case SSA_NAME:
																									    if (gimple *_d11 = get_def (valueize, _q200))
																									      {
																										if (gassign *_a11 = dyn_cast <gassign *> (_d11))
																										  switch (gimple_assign_rhs_code (_a11))
																										    {
																										    case LT_EXPR:
																										      {
																											tree _q210 = gimple_assign_rhs1 (_a11);
																											_q210 = do_valueize (valueize, _q210);
																											tree _q211 = gimple_assign_rhs2 (_a11);
																											_q211 = do_valueize (valueize, _q211);
																											if ((_q210 == _q40 && ! TREE_SIDE_EFFECTS (_q210)) || (operand_equal_p (_q210, _q40, 0) && types_match (_q210, _q40)))
																											  {
																											    if (integer_zerop (_q211))
																											      {
																												if (gimple_max_value (_q181, valueize))
																												  {
																												    {
																												      tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																												      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																													{
																													  {
																													    res_ops[0] = captures[0];
																													    res_ops[1] = captures[1];
																													    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													    return true;
																													  }
																													}
																												    }
																												  }
																											      }
																											  }
																										        break;
																										      }
																										    default:;
																										    }
																									      }
																									    break;
																								          default:;
																								          }
																								        break;
																								      }
																								    default:;
																								    }
																							      }
																							    break;
																						          default:;
																						          }
																						        break;
																						      }
																						    default:;
																						    }
																					      }
																					    break;
																				          default:;
																				          }
																				      if (gimple_max_value (_q180, valueize))
																					{
																					  switch (TREE_CODE (_q181))
																					    {
																					    case SSA_NAME:
																					      if (gimple *_d9 = get_def (valueize, _q181))
																					        {
																						  if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																						    switch (gimple_assign_rhs_code (_a9))
																						      {
																						      case NEGATE_EXPR:
																						        {
																							  tree _q200 = gimple_assign_rhs1 (_a9);
																							  _q200 = do_valueize (valueize, _q200);
																							  switch (TREE_CODE (_q200))
																							    {
																							    case SSA_NAME:
																							      if (gimple *_d10 = get_def (valueize, _q200))
																							        {
																								  if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																								    switch (gimple_assign_rhs_code (_a10))
																								      {
																								      CASE_CONVERT:
																								        {
																									  tree _q210 = gimple_assign_rhs1 (_a10);
																									  _q210 = do_valueize (valueize, _q210);
																									  switch (TREE_CODE (_q210))
																									    {
																									    case SSA_NAME:
																									      if (gimple *_d11 = get_def (valueize, _q210))
																									        {
																										  if (gassign *_a11 = dyn_cast <gassign *> (_d11))
																										    switch (gimple_assign_rhs_code (_a11))
																										      {
																										      case LT_EXPR:
																										        {
																											  tree _q220 = gimple_assign_rhs1 (_a11);
																											  _q220 = do_valueize (valueize, _q220);
																											  tree _q221 = gimple_assign_rhs2 (_a11);
																											  _q221 = do_valueize (valueize, _q221);
																											  if ((_q220 == _q40 && ! TREE_SIDE_EFFECTS (_q220)) || (operand_equal_p (_q220, _q40, 0) && types_match (_q220, _q40)))
																											    {
																											      if (integer_zerop (_q221))
																												{
																												  {
																												    tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																												    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												      {
																													{
																													  res_ops[0] = captures[0];
																													  res_ops[1] = captures[1];
																													  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													  return true;
																													}
																												      }
																												  }
																											        }
																											    }
																										          break;
																										        }
																										      default:;
																										      }
																									        }
																									      break;
																									    default:;
																									    }
																								          break;
																								        }
																								      default:;
																								      }
																							        }
																							      break;
																							    default:;
																							    }
																						          break;
																						        }
																						      default:;
																						      }
																					        }
																					      break;
																					    default:;
																					    }
																				        }
																				        break;
																				      }
																				    default:;
																				    }
																			      }
																			    break;
																		          default:;
																		          }
																		      }
																		  }
																	      }
																	  }
																        break;
																      }
																    default:;
																    }
															      }
															    break;
														          default:;
														          }
														        break;
														      }
														    default:;
														    }
													      }
													    break;
												          default:;
												          }
												      }
												  }
											        }
											    }
											}
										        break;
										      }
										    default:;
										    }
									      }
									    break;
								          default:;
								          }
								      }
								  }
							          break;
							        }
							      case BIT_NOT_EXPR:
							        {
								  tree _q40 = gimple_assign_rhs1 (_a4);
								  _q40 = do_valueize (valueize, _q40);
								  switch (TREE_CODE (_q40))
								    {
								    case SSA_NAME:
								      if (gimple *_d5 = get_def (valueize, _q40))
								        {
									  if (gassign *_a5 = dyn_cast <gassign *> (_d5))
									    switch (gimple_assign_rhs_code (_a5))
									      {
									      case BIT_XOR_EXPR:
									        {
										  tree _q50 = gimple_assign_rhs1 (_a5);
										  _q50 = do_valueize (valueize, _q50);
										  tree _q51 = gimple_assign_rhs2 (_a5);
										  _q51 = do_valueize (valueize, _q51);
										  if (tree_swap_operands_p (_q50, _q51))
										    std::swap (_q50, _q51);
										  switch (TREE_CODE (_q31))
										    {
										    case SSA_NAME:
										      if (gimple *_d6 = get_def (valueize, _q31))
										        {
											  if (gassign *_a6 = dyn_cast <gassign *> (_d6))
											    switch (gimple_assign_rhs_code (_a6))
											      {
											      case BIT_XOR_EXPR:
											        {
												  tree _q80 = gimple_assign_rhs1 (_a6);
												  _q80 = do_valueize (valueize, _q80);
												  tree _q81 = gimple_assign_rhs2 (_a6);
												  _q81 = do_valueize (valueize, _q81);
												  if (tree_swap_operands_p (_q80, _q81))
												    std::swap (_q80, _q81);
												  if ((_q80 == _q50 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q50, 0) && types_match (_q80, _q50)))
												    {
												      {
													tree _q81_pops[1];
													if (gimple_nop_convert (_q81, _q81_pops, valueize))
													  {
													    tree _q100 = _q81_pops[0];
													    switch (TREE_CODE (_q100))
													      {
													      case SSA_NAME:
													        if (gimple *_d7 = get_def (valueize, _q100))
													          {
														    if (gassign *_a7 = dyn_cast <gassign *> (_d7))
														      switch (gimple_assign_rhs_code (_a7))
															{
															case PLUS_EXPR:
															  {
															    tree _q110 = gimple_assign_rhs1 (_a7);
															    _q110 = do_valueize (valueize, _q110);
															    tree _q111 = gimple_assign_rhs2 (_a7);
															    _q111 = do_valueize (valueize, _q111);
															    if (tree_swap_operands_p (_q110, _q111))
															      std::swap (_q110, _q111);
															    {
															      tree _q110_pops[1];
															      if (gimple_nop_convert (_q110, _q110_pops, valueize))
															        {
																  tree _q120 = _q110_pops[0];
																  if ((_q120 == _q50 && ! TREE_SIDE_EFFECTS (_q120)) || (operand_equal_p (_q120, _q50, 0) && types_match (_q120, _q50)))
																    {
																      {
																	tree _q111_pops[1];
																	if (gimple_nop_convert (_q111, _q111_pops, valueize))
																	  {
																	    tree _q140 = _q111_pops[0];
																	    if ((_q140 == _q51 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q51, 0) && types_match (_q140, _q51)))
																	      {
																		if (integer_zerop (_q21))
																		  {
																		    if ((_p1 == _q81 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q81, 0) && types_match (_p1, _q81)))
																		      {
																			switch (TREE_CODE (_p2))
																			  {
																			  case SSA_NAME:
																			    if (gimple *_d8 = get_def (valueize, _p2))
																			      {
																				if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																				  switch (gimple_assign_rhs_code (_a8))
																				    {
																				    case BIT_XOR_EXPR:
																				      {
																					tree _q180 = gimple_assign_rhs1 (_a8);
																					_q180 = do_valueize (valueize, _q180);
																					tree _q181 = gimple_assign_rhs2 (_a8);
																					_q181 = do_valueize (valueize, _q181);
																					if (tree_swap_operands_p (_q180, _q181))
																					  std::swap (_q180, _q181);
																					switch (TREE_CODE (_q180))
																					  {
																					  case SSA_NAME:
																					    if (gimple *_d9 = get_def (valueize, _q180))
																					      {
																						if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																						  switch (gimple_assign_rhs_code (_a9))
																						    {
																						    case NEGATE_EXPR:
																						      {
																							tree _q190 = gimple_assign_rhs1 (_a9);
																							_q190 = do_valueize (valueize, _q190);
																							switch (TREE_CODE (_q190))
																							  {
																							  case SSA_NAME:
																							    if (gimple *_d10 = get_def (valueize, _q190))
																							      {
																								if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																								  switch (gimple_assign_rhs_code (_a10))
																								    {
																								    CASE_CONVERT:
																								      {
																									tree _q200 = gimple_assign_rhs1 (_a10);
																									_q200 = do_valueize (valueize, _q200);
																									switch (TREE_CODE (_q200))
																									  {
																									  case SSA_NAME:
																									    if (gimple *_d11 = get_def (valueize, _q200))
																									      {
																										if (gassign *_a11 = dyn_cast <gassign *> (_d11))
																										  switch (gimple_assign_rhs_code (_a11))
																										    {
																										    case LT_EXPR:
																										      {
																											tree _q210 = gimple_assign_rhs1 (_a11);
																											_q210 = do_valueize (valueize, _q210);
																											tree _q211 = gimple_assign_rhs2 (_a11);
																											_q211 = do_valueize (valueize, _q211);
																											if ((_q210 == _q50 && ! TREE_SIDE_EFFECTS (_q210)) || (operand_equal_p (_q210, _q50, 0) && types_match (_q210, _q50)))
																											  {
																											    if (integer_zerop (_q211))
																											      {
																												if (gimple_max_value (_q181, valueize))
																												  {
																												    {
																												      tree captures[3] ATTRIBUTE_UNUSED = { _q50, _q51, _q81 };
																												      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																													{
																													  {
																													    res_ops[0] = captures[0];
																													    res_ops[1] = captures[1];
																													    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													    return true;
																													  }
																													}
																												    }
																												  }
																											      }
																											  }
																										        break;
																										      }
																										    default:;
																										    }
																									      }
																									    break;
																								          default:;
																								          }
																								        break;
																								      }
																								    default:;
																								    }
																							      }
																							    break;
																						          default:;
																						          }
																						        break;
																						      }
																						    default:;
																						    }
																					      }
																					    break;
																				          default:;
																				          }
																				      if (gimple_max_value (_q180, valueize))
																					{
																					  switch (TREE_CODE (_q181))
																					    {
																					    case SSA_NAME:
																					      if (gimple *_d9 = get_def (valueize, _q181))
																					        {
																						  if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																						    switch (gimple_assign_rhs_code (_a9))
																						      {
																						      case NEGATE_EXPR:
																						        {
																							  tree _q200 = gimple_assign_rhs1 (_a9);
																							  _q200 = do_valueize (valueize, _q200);
																							  switch (TREE_CODE (_q200))
																							    {
																							    case SSA_NAME:
																							      if (gimple *_d10 = get_def (valueize, _q200))
																							        {
																								  if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																								    switch (gimple_assign_rhs_code (_a10))
																								      {
																								      CASE_CONVERT:
																								        {
																									  tree _q210 = gimple_assign_rhs1 (_a10);
																									  _q210 = do_valueize (valueize, _q210);
																									  switch (TREE_CODE (_q210))
																									    {
																									    case SSA_NAME:
																									      if (gimple *_d11 = get_def (valueize, _q210))
																									        {
																										  if (gassign *_a11 = dyn_cast <gassign *> (_d11))
																										    switch (gimple_assign_rhs_code (_a11))
																										      {
																										      case LT_EXPR:
																										        {
																											  tree _q220 = gimple_assign_rhs1 (_a11);
																											  _q220 = do_valueize (valueize, _q220);
																											  tree _q221 = gimple_assign_rhs2 (_a11);
																											  _q221 = do_valueize (valueize, _q221);
																											  if ((_q220 == _q50 && ! TREE_SIDE_EFFECTS (_q220)) || (operand_equal_p (_q220, _q50, 0) && types_match (_q220, _q50)))
																											    {
																											      if (integer_zerop (_q221))
																												{
																												  {
																												    tree captures[3] ATTRIBUTE_UNUSED = { _q50, _q51, _q81 };
																												    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												      {
																													{
																													  res_ops[0] = captures[0];
																													  res_ops[1] = captures[1];
																													  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													  return true;
																													}
																												      }
																												  }
																											        }
																											    }
																										          break;
																										        }
																										      default:;
																										      }
																									        }
																									      break;
																									    default:;
																									    }
																								          break;
																								        }
																								      default:;
																								      }
																							        }
																							      break;
																							    default:;
																							    }
																						          break;
																						        }
																						      default:;
																						      }
																					        }
																					      break;
																					    default:;
																					    }
																				        }
																				        break;
																				      }
																				    default:;
																				    }
																			      }
																			    break;
																		          default:;
																		          }
																		      }
																		  }
																	      }
																	  }
																      }
																    }
															        }
															    }
															    break;
															  }
															default:;
															}
													          }
													        break;
													      default:;
													      }
													  }
												      }
												    }
												  if ((_q80 == _q51 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q51, 0) && types_match (_q80, _q51)))
												    {
												      {
													tree _q81_pops[1];
													if (gimple_nop_convert (_q81, _q81_pops, valueize))
													  {
													    tree _q100 = _q81_pops[0];
													    switch (TREE_CODE (_q100))
													      {
													      case SSA_NAME:
													        if (gimple *_d7 = get_def (valueize, _q100))
													          {
														    if (gassign *_a7 = dyn_cast <gassign *> (_d7))
														      switch (gimple_assign_rhs_code (_a7))
															{
															case PLUS_EXPR:
															  {
															    tree _q110 = gimple_assign_rhs1 (_a7);
															    _q110 = do_valueize (valueize, _q110);
															    tree _q111 = gimple_assign_rhs2 (_a7);
															    _q111 = do_valueize (valueize, _q111);
															    if (tree_swap_operands_p (_q110, _q111))
															      std::swap (_q110, _q111);
															    {
															      tree _q110_pops[1];
															      if (gimple_nop_convert (_q110, _q110_pops, valueize))
															        {
																  tree _q120 = _q110_pops[0];
																  if ((_q120 == _q51 && ! TREE_SIDE_EFFECTS (_q120)) || (operand_equal_p (_q120, _q51, 0) && types_match (_q120, _q51)))
																    {
																      {
																	tree _q111_pops[1];
																	if (gimple_nop_convert (_q111, _q111_pops, valueize))
																	  {
																	    tree _q140 = _q111_pops[0];
																	    if ((_q140 == _q50 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q50, 0) && types_match (_q140, _q50)))
																	      {
																		if (integer_zerop (_q21))
																		  {
																		    if ((_p1 == _q81 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q81, 0) && types_match (_p1, _q81)))
																		      {
																			switch (TREE_CODE (_p2))
																			  {
																			  case SSA_NAME:
																			    if (gimple *_d8 = get_def (valueize, _p2))
																			      {
																				if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																				  switch (gimple_assign_rhs_code (_a8))
																				    {
																				    case BIT_XOR_EXPR:
																				      {
																					tree _q180 = gimple_assign_rhs1 (_a8);
																					_q180 = do_valueize (valueize, _q180);
																					tree _q181 = gimple_assign_rhs2 (_a8);
																					_q181 = do_valueize (valueize, _q181);
																					if (tree_swap_operands_p (_q180, _q181))
																					  std::swap (_q180, _q181);
																					switch (TREE_CODE (_q180))
																					  {
																					  case SSA_NAME:
																					    if (gimple *_d9 = get_def (valueize, _q180))
																					      {
																						if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																						  switch (gimple_assign_rhs_code (_a9))
																						    {
																						    case NEGATE_EXPR:
																						      {
																							tree _q190 = gimple_assign_rhs1 (_a9);
																							_q190 = do_valueize (valueize, _q190);
																							switch (TREE_CODE (_q190))
																							  {
																							  case SSA_NAME:
																							    if (gimple *_d10 = get_def (valueize, _q190))
																							      {
																								if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																								  switch (gimple_assign_rhs_code (_a10))
																								    {
																								    CASE_CONVERT:
																								      {
																									tree _q200 = gimple_assign_rhs1 (_a10);
																									_q200 = do_valueize (valueize, _q200);
																									switch (TREE_CODE (_q200))
																									  {
																									  case SSA_NAME:
																									    if (gimple *_d11 = get_def (valueize, _q200))
																									      {
																										if (gassign *_a11 = dyn_cast <gassign *> (_d11))
																										  switch (gimple_assign_rhs_code (_a11))
																										    {
																										    case LT_EXPR:
																										      {
																											tree _q210 = gimple_assign_rhs1 (_a11);
																											_q210 = do_valueize (valueize, _q210);
																											tree _q211 = gimple_assign_rhs2 (_a11);
																											_q211 = do_valueize (valueize, _q211);
																											if ((_q210 == _q51 && ! TREE_SIDE_EFFECTS (_q210)) || (operand_equal_p (_q210, _q51, 0) && types_match (_q210, _q51)))
																											  {
																											    if (integer_zerop (_q211))
																											      {
																												if (gimple_max_value (_q181, valueize))
																												  {
																												    {
																												      tree captures[3] ATTRIBUTE_UNUSED = { _q51, _q50, _q81 };
																												      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																													{
																													  {
																													    res_ops[0] = captures[0];
																													    res_ops[1] = captures[1];
																													    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													    return true;
																													  }
																													}
																												    }
																												  }
																											      }
																											  }
																										        break;
																										      }
																										    default:;
																										    }
																									      }
																									    break;
																								          default:;
																								          }
																								        break;
																								      }
																								    default:;
																								    }
																							      }
																							    break;
																						          default:;
																						          }
																						        break;
																						      }
																						    default:;
																						    }
																					      }
																					    break;
																				          default:;
																				          }
																				      if (gimple_max_value (_q180, valueize))
																					{
																					  switch (TREE_CODE (_q181))
																					    {
																					    case SSA_NAME:
																					      if (gimple *_d9 = get_def (valueize, _q181))
																					        {
																						  if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																						    switch (gimple_assign_rhs_code (_a9))
																						      {
																						      case NEGATE_EXPR:
																						        {
																							  tree _q200 = gimple_assign_rhs1 (_a9);
																							  _q200 = do_valueize (valueize, _q200);
																							  switch (TREE_CODE (_q200))
																							    {
																							    case SSA_NAME:
																							      if (gimple *_d10 = get_def (valueize, _q200))
																							        {
																								  if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																								    switch (gimple_assign_rhs_code (_a10))
																								      {
																								      CASE_CONVERT:
																								        {
																									  tree _q210 = gimple_assign_rhs1 (_a10);
																									  _q210 = do_valueize (valueize, _q210);
																									  switch (TREE_CODE (_q210))
																									    {
																									    case SSA_NAME:
																									      if (gimple *_d11 = get_def (valueize, _q210))
																									        {
																										  if (gassign *_a11 = dyn_cast <gassign *> (_d11))
																										    switch (gimple_assign_rhs_code (_a11))
																										      {
																										      case LT_EXPR:
																										        {
																											  tree _q220 = gimple_assign_rhs1 (_a11);
																											  _q220 = do_valueize (valueize, _q220);
																											  tree _q221 = gimple_assign_rhs2 (_a11);
																											  _q221 = do_valueize (valueize, _q221);
																											  if ((_q220 == _q51 && ! TREE_SIDE_EFFECTS (_q220)) || (operand_equal_p (_q220, _q51, 0) && types_match (_q220, _q51)))
																											    {
																											      if (integer_zerop (_q221))
																												{
																												  {
																												    tree captures[3] ATTRIBUTE_UNUSED = { _q51, _q50, _q81 };
																												    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												      {
																													{
																													  res_ops[0] = captures[0];
																													  res_ops[1] = captures[1];
																													  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													  return true;
																													}
																												      }
																												  }
																											        }
																											    }
																										          break;
																										        }
																										      default:;
																										      }
																									        }
																									      break;
																									    default:;
																									    }
																								          break;
																								        }
																								      default:;
																								      }
																							        }
																							      break;
																							    default:;
																							    }
																						          break;
																						        }
																						      default:;
																						      }
																					        }
																					      break;
																					    default:;
																					    }
																				        }
																				        break;
																				      }
																				    default:;
																				    }
																			      }
																			    break;
																		          default:;
																		          }
																		      }
																		  }
																	      }
																	  }
																      }
																    }
															        }
															    }
															    break;
															  }
															default:;
															}
													          }
													        break;
													      default:;
													      }
													  }
												      }
												    }
											          break;
											        }
											      default:;
											      }
										        }
										      break;
										    default:;
										    }
									          break;
									        }
									      default:;
									      }
								        }
								      break;
								    default:;
								    }
							          break;
							        }
							      default:;
							      }
						        }
						      break;
						    default:;
						    }
					          break;
					        }
					      default:;
					      }
				        }
				      break;
				    default:;
				    }
			          break;
			        }
			      case BIT_AND_EXPR:
			        {
				  tree _q20 = gimple_assign_rhs1 (_a2);
				  _q20 = do_valueize (valueize, _q20);
				  tree _q21 = gimple_assign_rhs2 (_a2);
				  _q21 = do_valueize (valueize, _q21);
				  if (tree_swap_operands_p (_q20, _q21))
				    std::swap (_q20, _q21);
				  switch (TREE_CODE (_q20))
				    {
				    case SSA_NAME:
				      if (gimple *_d3 = get_def (valueize, _q20))
				        {
					  if (gassign *_a3 = dyn_cast <gassign *> (_d3))
					    switch (gimple_assign_rhs_code (_a3))
					      {
					      case LT_EXPR:
					        {
						  tree _q30 = gimple_assign_rhs1 (_a3);
						  _q30 = do_valueize (valueize, _q30);
						  tree _q31 = gimple_assign_rhs2 (_a3);
						  _q31 = do_valueize (valueize, _q31);
						  switch (TREE_CODE (_q30))
						    {
						    case SSA_NAME:
						      if (gimple *_d4 = get_def (valueize, _q30))
						        {
							  if (gassign *_a4 = dyn_cast <gassign *> (_d4))
							    switch (gimple_assign_rhs_code (_a4))
							      {
							      case BIT_XOR_EXPR:
							        {
								  tree _q40 = gimple_assign_rhs1 (_a4);
								  _q40 = do_valueize (valueize, _q40);
								  tree _q41 = gimple_assign_rhs2 (_a4);
								  _q41 = do_valueize (valueize, _q41);
								  if (tree_swap_operands_p (_q40, _q41))
								    std::swap (_q40, _q41);
								  {
								    tree _q41_pops[1];
								    if (gimple_nop_convert (_q41, _q41_pops, valueize))
								      {
									tree _q60 = _q41_pops[0];
									switch (TREE_CODE (_q60))
									  {
									  case SSA_NAME:
									    if (gimple *_d5 = get_def (valueize, _q60))
									      {
										if (gassign *_a5 = dyn_cast <gassign *> (_d5))
										  switch (gimple_assign_rhs_code (_a5))
										    {
										    case PLUS_EXPR:
										      {
											tree _q70 = gimple_assign_rhs1 (_a5);
											_q70 = do_valueize (valueize, _q70);
											tree _q71 = gimple_assign_rhs2 (_a5);
											_q71 = do_valueize (valueize, _q71);
											if (tree_swap_operands_p (_q70, _q71))
											  std::swap (_q70, _q71);
											{
											  tree _q70_pops[1];
											  if (gimple_nop_convert (_q70, _q70_pops, valueize))
											    {
											      tree _q80 = _q70_pops[0];
											      if ((_q80 == _q40 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q40, 0) && types_match (_q80, _q40)))
												{
												  {
												    tree _q71_pops[1];
												    if (gimple_nop_convert (_q71, _q71_pops, valueize))
												      {
													tree _q100 = _q71_pops[0];
													if (integer_zerop (_q31))
													  {
													    switch (TREE_CODE (_q21))
													      {
													      case SSA_NAME:
													        if (gimple *_d6 = get_def (valueize, _q21))
													          {
														    if (gassign *_a6 = dyn_cast <gassign *> (_d6))
														      switch (gimple_assign_rhs_code (_a6))
															{
															case GE_EXPR:
															  {
															    tree _q130 = gimple_assign_rhs1 (_a6);
															    _q130 = do_valueize (valueize, _q130);
															    tree _q131 = gimple_assign_rhs2 (_a6);
															    _q131 = do_valueize (valueize, _q131);
															    switch (TREE_CODE (_q130))
															      {
															      case SSA_NAME:
															        if (gimple *_d7 = get_def (valueize, _q130))
															          {
																    if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																      switch (gimple_assign_rhs_code (_a7))
																	{
																	case BIT_XOR_EXPR:
																	  {
																	    tree _q140 = gimple_assign_rhs1 (_a7);
																	    _q140 = do_valueize (valueize, _q140);
																	    tree _q141 = gimple_assign_rhs2 (_a7);
																	    _q141 = do_valueize (valueize, _q141);
																	    if (tree_swap_operands_p (_q140, _q141))
																	      std::swap (_q140, _q141);
																	    if ((_q140 == _q40 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q40, 0) && types_match (_q140, _q40)))
																	      {
																		if ((_q141 == _q100 && ! TREE_SIDE_EFFECTS (_q141)) || (operand_equal_p (_q141, _q100, 0) && types_match (_q141, _q100)))
																		  {
																		    if (integer_zerop (_q131))
																		      {
																			{
																			  tree _p1_pops[1];
																			  if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																			    {
																			      tree _q180 = _p1_pops[0];
																			      if ((_q180 == _q40 && ! TREE_SIDE_EFFECTS (_q180)) || (operand_equal_p (_q180, _q40, 0) && types_match (_q180, _q40)))
																				{
																				  if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																				    {
																				      {
																					tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																					if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																					  {
																					    {
																					      res_ops[0] = captures[0];
																					      res_ops[1] = captures[1];
																					      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 74, __FILE__, __LINE__, false);
																					      return true;
																					    }
																					  }
																				      }
																				    }
																			        }
																			    }
																			}
																		      }
																		  }
																	      }
																	    if ((_q140 == _q100 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q100, 0) && types_match (_q140, _q100)))
																	      {
																		if ((_q141 == _q40 && ! TREE_SIDE_EFFECTS (_q141)) || (operand_equal_p (_q141, _q40, 0) && types_match (_q141, _q40)))
																		  {
																		    if (integer_zerop (_q131))
																		      {
																			{
																			  tree _p1_pops[1];
																			  if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																			    {
																			      tree _q180 = _p1_pops[0];
																			      if ((_q180 == _q40 && ! TREE_SIDE_EFFECTS (_q180)) || (operand_equal_p (_q180, _q40, 0) && types_match (_q180, _q40)))
																				{
																				  if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																				    {
																				      {
																					tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																					if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																					  {
																					    {
																					      res_ops[0] = captures[0];
																					      res_ops[1] = captures[1];
																					      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 74, __FILE__, __LINE__, false);
																					      return true;
																					    }
																					  }
																				      }
																				    }
																			        }
																			    }
																			}
																		      }
																		  }
																	      }
																	    break;
																	  }
																	default:;
																	}
															          }
															        break;
															      default:;
															      }
															    break;
															  }
															case BIT_NOT_EXPR:
															  {
															    tree _q130 = gimple_assign_rhs1 (_a6);
															    _q130 = do_valueize (valueize, _q130);
															    switch (TREE_CODE (_q130))
															      {
															      case SSA_NAME:
															        if (gimple *_d7 = get_def (valueize, _q130))
															          {
																    if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																      switch (gimple_assign_rhs_code (_a7))
																	{
																	case LT_EXPR:
																	  {
																	    tree _q140 = gimple_assign_rhs1 (_a7);
																	    _q140 = do_valueize (valueize, _q140);
																	    tree _q141 = gimple_assign_rhs2 (_a7);
																	    _q141 = do_valueize (valueize, _q141);
																	    switch (TREE_CODE (_q140))
																	      {
																	      case SSA_NAME:
																	        if (gimple *_d8 = get_def (valueize, _q140))
																	          {
																		    if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																		      switch (gimple_assign_rhs_code (_a8))
																			{
																			case BIT_XOR_EXPR:
																			  {
																			    tree _q150 = gimple_assign_rhs1 (_a8);
																			    _q150 = do_valueize (valueize, _q150);
																			    tree _q151 = gimple_assign_rhs2 (_a8);
																			    _q151 = do_valueize (valueize, _q151);
																			    if (tree_swap_operands_p (_q150, _q151))
																			      std::swap (_q150, _q151);
																			    if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																			      {
																				if ((_q151 == _q100 && ! TREE_SIDE_EFFECTS (_q151)) || (operand_equal_p (_q151, _q100, 0) && types_match (_q151, _q100)))
																				  {
																				    if (integer_zerop (_q141))
																				      {
																					{
																					  tree _p1_pops[1];
																					  if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																					    {
																					      tree _q190 = _p1_pops[0];
																					      if ((_q190 == _q40 && ! TREE_SIDE_EFFECTS (_q190)) || (operand_equal_p (_q190, _q40, 0) && types_match (_q190, _q40)))
																						{
																						  if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																						    {
																						      {
																							tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																							if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																							  {
																							    {
																							      res_ops[0] = captures[0];
																							      res_ops[1] = captures[1];
																							      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 75, __FILE__, __LINE__, false);
																							      return true;
																							    }
																							  }
																						      }
																						    }
																					        }
																					    }
																					}
																				      }
																				  }
																			      }
																			    if ((_q150 == _q100 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q100, 0) && types_match (_q150, _q100)))
																			      {
																				if ((_q151 == _q40 && ! TREE_SIDE_EFFECTS (_q151)) || (operand_equal_p (_q151, _q40, 0) && types_match (_q151, _q40)))
																				  {
																				    if (integer_zerop (_q141))
																				      {
																					{
																					  tree _p1_pops[1];
																					  if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																					    {
																					      tree _q190 = _p1_pops[0];
																					      if ((_q190 == _q40 && ! TREE_SIDE_EFFECTS (_q190)) || (operand_equal_p (_q190, _q40, 0) && types_match (_q190, _q40)))
																						{
																						  if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																						    {
																						      {
																							tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																							if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																							  {
																							    {
																							      res_ops[0] = captures[0];
																							      res_ops[1] = captures[1];
																							      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 75, __FILE__, __LINE__, false);
																							      return true;
																							    }
																							  }
																						      }
																						    }
																					        }
																					    }
																					}
																				      }
																				  }
																			      }
																			    break;
																			  }
																			default:;
																			}
																	          }
																	        break;
																	      default:;
																	      }
																	    break;
																	  }
																	default:;
																	}
															          }
															        break;
															      default:;
															      }
															    break;
															  }
															default:;
															}
													          }
													        break;
													      default:;
													      }
													  }
												      }
												  }
											        }
											    }
											}
										        break;
										      }
										    default:;
										    }
									      }
									    break;
								          default:;
								          }
								      }
								  }
							          break;
							        }
							      default:;
							      }
						        }
						      break;
						    default:;
						    }
					          break;
					        }
					      case GE_EXPR:
					        {
						  tree _q30 = gimple_assign_rhs1 (_a3);
						  _q30 = do_valueize (valueize, _q30);
						  tree _q31 = gimple_assign_rhs2 (_a3);
						  _q31 = do_valueize (valueize, _q31);
						  switch (TREE_CODE (_q30))
						    {
						    case SSA_NAME:
						      if (gimple *_d4 = get_def (valueize, _q30))
						        {
							  if (gassign *_a4 = dyn_cast <gassign *> (_d4))
							    switch (gimple_assign_rhs_code (_a4))
							      {
							      case BIT_XOR_EXPR:
							        {
								  tree _q40 = gimple_assign_rhs1 (_a4);
								  _q40 = do_valueize (valueize, _q40);
								  tree _q41 = gimple_assign_rhs2 (_a4);
								  _q41 = do_valueize (valueize, _q41);
								  if (tree_swap_operands_p (_q40, _q41))
								    std::swap (_q40, _q41);
								  if (integer_zerop (_q31))
								    {
								      switch (TREE_CODE (_q21))
								        {
									case SSA_NAME:
									  if (gimple *_d5 = get_def (valueize, _q21))
									    {
									      if (gassign *_a5 = dyn_cast <gassign *> (_d5))
									        switch (gimple_assign_rhs_code (_a5))
										  {
										  case LT_EXPR:
										    {
										      tree _q80 = gimple_assign_rhs1 (_a5);
										      _q80 = do_valueize (valueize, _q80);
										      tree _q81 = gimple_assign_rhs2 (_a5);
										      _q81 = do_valueize (valueize, _q81);
										      switch (TREE_CODE (_q80))
										        {
											case SSA_NAME:
											  if (gimple *_d6 = get_def (valueize, _q80))
											    {
											      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
											        switch (gimple_assign_rhs_code (_a6))
												  {
												  case BIT_XOR_EXPR:
												    {
												      tree _q90 = gimple_assign_rhs1 (_a6);
												      _q90 = do_valueize (valueize, _q90);
												      tree _q91 = gimple_assign_rhs2 (_a6);
												      _q91 = do_valueize (valueize, _q91);
												      if (tree_swap_operands_p (_q90, _q91))
												        std::swap (_q90, _q91);
												      if ((_q90 == _q40 && ! TREE_SIDE_EFFECTS (_q90)) || (operand_equal_p (_q90, _q40, 0) && types_match (_q90, _q40)))
													{
													  {
													    tree _q91_pops[1];
													    if (gimple_nop_convert (_q91, _q91_pops, valueize))
													      {
														tree _q110 = _q91_pops[0];
														switch (TREE_CODE (_q110))
														  {
														  case SSA_NAME:
														    if (gimple *_d7 = get_def (valueize, _q110))
														      {
															if (gassign *_a7 = dyn_cast <gassign *> (_d7))
															  switch (gimple_assign_rhs_code (_a7))
															    {
															    case PLUS_EXPR:
															      {
																tree _q120 = gimple_assign_rhs1 (_a7);
																_q120 = do_valueize (valueize, _q120);
																tree _q121 = gimple_assign_rhs2 (_a7);
																_q121 = do_valueize (valueize, _q121);
																if (tree_swap_operands_p (_q120, _q121))
																  std::swap (_q120, _q121);
																{
																  tree _q120_pops[1];
																  if (gimple_nop_convert (_q120, _q120_pops, valueize))
																    {
																      tree _q130 = _q120_pops[0];
																      if ((_q130 == _q40 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q40, 0) && types_match (_q130, _q40)))
																	{
																	  {
																	    tree _q121_pops[1];
																	    if (gimple_nop_convert (_q121, _q121_pops, valueize))
																	      {
																		tree _q150 = _q121_pops[0];
																		if ((_q150 == _q41 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q41, 0) && types_match (_q150, _q41)))
																		  {
																		    if (integer_zerop (_q81))
																		      {
																			{
																			  tree _p1_pops[1];
																			  if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																			    {
																			      tree _q180 = _p1_pops[0];
																			      if ((_q180 == _q40 && ! TREE_SIDE_EFFECTS (_q180)) || (operand_equal_p (_q180, _q40, 0) && types_match (_q180, _q40)))
																				{
																				  if ((_p2 == _q91 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q91, 0) && types_match (_p2, _q91)))
																				    {
																				      {
																					tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q41, _q91 };
																					if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																					  {
																					    {
																					      res_ops[0] = captures[0];
																					      res_ops[1] = captures[1];
																					      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 74, __FILE__, __LINE__, false);
																					      return true;
																					    }
																					  }
																				      }
																				    }
																			        }
																			    }
																			}
																		      }
																		  }
																	      }
																	  }
																        }
																    }
																}
															        break;
															      }
															    default:;
															    }
														      }
														    break;
													          default:;
													          }
													      }
													  }
												        }
												      if ((_q90 == _q41 && ! TREE_SIDE_EFFECTS (_q90)) || (operand_equal_p (_q90, _q41, 0) && types_match (_q90, _q41)))
													{
													  {
													    tree _q91_pops[1];
													    if (gimple_nop_convert (_q91, _q91_pops, valueize))
													      {
														tree _q110 = _q91_pops[0];
														switch (TREE_CODE (_q110))
														  {
														  case SSA_NAME:
														    if (gimple *_d7 = get_def (valueize, _q110))
														      {
															if (gassign *_a7 = dyn_cast <gassign *> (_d7))
															  switch (gimple_assign_rhs_code (_a7))
															    {
															    case PLUS_EXPR:
															      {
																tree _q120 = gimple_assign_rhs1 (_a7);
																_q120 = do_valueize (valueize, _q120);
																tree _q121 = gimple_assign_rhs2 (_a7);
																_q121 = do_valueize (valueize, _q121);
																if (tree_swap_operands_p (_q120, _q121))
																  std::swap (_q120, _q121);
																{
																  tree _q120_pops[1];
																  if (gimple_nop_convert (_q120, _q120_pops, valueize))
																    {
																      tree _q130 = _q120_pops[0];
																      if ((_q130 == _q41 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q41, 0) && types_match (_q130, _q41)))
																	{
																	  {
																	    tree _q121_pops[1];
																	    if (gimple_nop_convert (_q121, _q121_pops, valueize))
																	      {
																		tree _q150 = _q121_pops[0];
																		if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																		  {
																		    if (integer_zerop (_q81))
																		      {
																			{
																			  tree _p1_pops[1];
																			  if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																			    {
																			      tree _q180 = _p1_pops[0];
																			      if ((_q180 == _q41 && ! TREE_SIDE_EFFECTS (_q180)) || (operand_equal_p (_q180, _q41, 0) && types_match (_q180, _q41)))
																				{
																				  if ((_p2 == _q91 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q91, 0) && types_match (_p2, _q91)))
																				    {
																				      {
																					tree captures[3] ATTRIBUTE_UNUSED = { _q41, _q40, _q91 };
																					if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																					  {
																					    {
																					      res_ops[0] = captures[0];
																					      res_ops[1] = captures[1];
																					      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 74, __FILE__, __LINE__, false);
																					      return true;
																					    }
																					  }
																				      }
																				    }
																			        }
																			    }
																			}
																		      }
																		  }
																	      }
																	  }
																        }
																    }
																}
															        break;
															      }
															    default:;
															    }
														      }
														    break;
													          default:;
													          }
													      }
													  }
												        }
												      break;
												    }
												  default:;
												  }
											    }
											  break;
										        default:;
										        }
										      break;
										    }
										  default:;
										  }
									    }
									  break;
								        default:;
								        }
								    }
							          break;
							        }
							      default:;
							      }
						        }
						      break;
						    default:;
						    }
					          break;
					        }
					      case BIT_NOT_EXPR:
					        {
						  tree _q30 = gimple_assign_rhs1 (_a3);
						  _q30 = do_valueize (valueize, _q30);
						  switch (TREE_CODE (_q30))
						    {
						    case SSA_NAME:
						      if (gimple *_d4 = get_def (valueize, _q30))
						        {
							  if (gassign *_a4 = dyn_cast <gassign *> (_d4))
							    switch (gimple_assign_rhs_code (_a4))
							      {
							      case LT_EXPR:
							        {
								  tree _q40 = gimple_assign_rhs1 (_a4);
								  _q40 = do_valueize (valueize, _q40);
								  tree _q41 = gimple_assign_rhs2 (_a4);
								  _q41 = do_valueize (valueize, _q41);
								  switch (TREE_CODE (_q40))
								    {
								    case SSA_NAME:
								      if (gimple *_d5 = get_def (valueize, _q40))
								        {
									  if (gassign *_a5 = dyn_cast <gassign *> (_d5))
									    switch (gimple_assign_rhs_code (_a5))
									      {
									      case BIT_XOR_EXPR:
									        {
										  tree _q50 = gimple_assign_rhs1 (_a5);
										  _q50 = do_valueize (valueize, _q50);
										  tree _q51 = gimple_assign_rhs2 (_a5);
										  _q51 = do_valueize (valueize, _q51);
										  if (tree_swap_operands_p (_q50, _q51))
										    std::swap (_q50, _q51);
										  if (integer_zerop (_q41))
										    {
										      switch (TREE_CODE (_q21))
										        {
											case SSA_NAME:
											  if (gimple *_d6 = get_def (valueize, _q21))
											    {
											      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
											        switch (gimple_assign_rhs_code (_a6))
												  {
												  case LT_EXPR:
												    {
												      tree _q90 = gimple_assign_rhs1 (_a6);
												      _q90 = do_valueize (valueize, _q90);
												      tree _q91 = gimple_assign_rhs2 (_a6);
												      _q91 = do_valueize (valueize, _q91);
												      switch (TREE_CODE (_q90))
												        {
													case SSA_NAME:
													  if (gimple *_d7 = get_def (valueize, _q90))
													    {
													      if (gassign *_a7 = dyn_cast <gassign *> (_d7))
													        switch (gimple_assign_rhs_code (_a7))
														  {
														  case BIT_XOR_EXPR:
														    {
														      tree _q100 = gimple_assign_rhs1 (_a7);
														      _q100 = do_valueize (valueize, _q100);
														      tree _q101 = gimple_assign_rhs2 (_a7);
														      _q101 = do_valueize (valueize, _q101);
														      if (tree_swap_operands_p (_q100, _q101))
														        std::swap (_q100, _q101);
														      if ((_q100 == _q50 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q50, 0) && types_match (_q100, _q50)))
															{
															  {
															    tree _q101_pops[1];
															    if (gimple_nop_convert (_q101, _q101_pops, valueize))
															      {
																tree _q120 = _q101_pops[0];
																switch (TREE_CODE (_q120))
																  {
																  case SSA_NAME:
																    if (gimple *_d8 = get_def (valueize, _q120))
																      {
																	if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																	  switch (gimple_assign_rhs_code (_a8))
																	    {
																	    case PLUS_EXPR:
																	      {
																		tree _q130 = gimple_assign_rhs1 (_a8);
																		_q130 = do_valueize (valueize, _q130);
																		tree _q131 = gimple_assign_rhs2 (_a8);
																		_q131 = do_valueize (valueize, _q131);
																		if (tree_swap_operands_p (_q130, _q131))
																		  std::swap (_q130, _q131);
																		{
																		  tree _q130_pops[1];
																		  if (gimple_nop_convert (_q130, _q130_pops, valueize))
																		    {
																		      tree _q140 = _q130_pops[0];
																		      if ((_q140 == _q50 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q50, 0) && types_match (_q140, _q50)))
																			{
																			  {
																			    tree _q131_pops[1];
																			    if (gimple_nop_convert (_q131, _q131_pops, valueize))
																			      {
																				tree _q160 = _q131_pops[0];
																				if ((_q160 == _q51 && ! TREE_SIDE_EFFECTS (_q160)) || (operand_equal_p (_q160, _q51, 0) && types_match (_q160, _q51)))
																				  {
																				    if (integer_zerop (_q91))
																				      {
																					{
																					  tree _p1_pops[1];
																					  if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																					    {
																					      tree _q190 = _p1_pops[0];
																					      if ((_q190 == _q50 && ! TREE_SIDE_EFFECTS (_q190)) || (operand_equal_p (_q190, _q50, 0) && types_match (_q190, _q50)))
																						{
																						  if ((_p2 == _q101 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q101, 0) && types_match (_p2, _q101)))
																						    {
																						      {
																							tree captures[3] ATTRIBUTE_UNUSED = { _q50, _q51, _q101 };
																							if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																							  {
																							    {
																							      res_ops[0] = captures[0];
																							      res_ops[1] = captures[1];
																							      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 75, __FILE__, __LINE__, false);
																							      return true;
																							    }
																							  }
																						      }
																						    }
																					        }
																					    }
																					}
																				      }
																				  }
																			      }
																			  }
																		        }
																		    }
																		}
																	        break;
																	      }
																	    default:;
																	    }
																      }
																    break;
															          default:;
															          }
															      }
															  }
														        }
														      if ((_q100 == _q51 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q51, 0) && types_match (_q100, _q51)))
															{
															  {
															    tree _q101_pops[1];
															    if (gimple_nop_convert (_q101, _q101_pops, valueize))
															      {
																tree _q120 = _q101_pops[0];
																switch (TREE_CODE (_q120))
																  {
																  case SSA_NAME:
																    if (gimple *_d8 = get_def (valueize, _q120))
																      {
																	if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																	  switch (gimple_assign_rhs_code (_a8))
																	    {
																	    case PLUS_EXPR:
																	      {
																		tree _q130 = gimple_assign_rhs1 (_a8);
																		_q130 = do_valueize (valueize, _q130);
																		tree _q131 = gimple_assign_rhs2 (_a8);
																		_q131 = do_valueize (valueize, _q131);
																		if (tree_swap_operands_p (_q130, _q131))
																		  std::swap (_q130, _q131);
																		{
																		  tree _q130_pops[1];
																		  if (gimple_nop_convert (_q130, _q130_pops, valueize))
																		    {
																		      tree _q140 = _q130_pops[0];
																		      if ((_q140 == _q51 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q51, 0) && types_match (_q140, _q51)))
																			{
																			  {
																			    tree _q131_pops[1];
																			    if (gimple_nop_convert (_q131, _q131_pops, valueize))
																			      {
																				tree _q160 = _q131_pops[0];
																				if ((_q160 == _q50 && ! TREE_SIDE_EFFECTS (_q160)) || (operand_equal_p (_q160, _q50, 0) && types_match (_q160, _q50)))
																				  {
																				    if (integer_zerop (_q91))
																				      {
																					{
																					  tree _p1_pops[1];
																					  if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																					    {
																					      tree _q190 = _p1_pops[0];
																					      if ((_q190 == _q51 && ! TREE_SIDE_EFFECTS (_q190)) || (operand_equal_p (_q190, _q51, 0) && types_match (_q190, _q51)))
																						{
																						  if ((_p2 == _q101 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q101, 0) && types_match (_p2, _q101)))
																						    {
																						      {
																							tree captures[3] ATTRIBUTE_UNUSED = { _q51, _q50, _q101 };
																							if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																							  {
																							    {
																							      res_ops[0] = captures[0];
																							      res_ops[1] = captures[1];
																							      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 75, __FILE__, __LINE__, false);
																							      return true;
																							    }
																							  }
																						      }
																						    }
																					        }
																					    }
																					}
																				      }
																				  }
																			      }
																			  }
																		        }
																		    }
																		}
																	        break;
																	      }
																	    default:;
																	    }
																      }
																    break;
															          default:;
															          }
															      }
															  }
														        }
														      break;
														    }
														  default:;
														  }
													    }
													  break;
												        default:;
												        }
												      break;
												    }
												  default:;
												  }
											    }
											  break;
										        default:;
										        }
										    }
									          break;
									        }
									      default:;
									      }
								        }
								      break;
								    default:;
								    }
							          break;
							        }
							      default:;
							      }
						        }
						      break;
						    default:;
						    }
					          break;
					        }
					      default:;
					      }
				        }
				      break;
				    default:;
				    }
			          break;
			        }
			      case NE_EXPR:
			        {
				  tree _q20 = gimple_assign_rhs1 (_a2);
				  _q20 = do_valueize (valueize, _q20);
				  tree _q21 = gimple_assign_rhs2 (_a2);
				  _q21 = do_valueize (valueize, _q21);
				  if (tree_swap_operands_p (_q20, _q21))
				    std::swap (_q20, _q21);
				  switch (TREE_CODE (_q20))
				    {
				    case SSA_NAME:
				      if (gimple *_d3 = get_def (valueize, _q20))
				        {
					  if (gassign *_a3 = dyn_cast <gassign *> (_d3))
					    switch (gimple_assign_rhs_code (_a3))
					      {
					      case IMAGPART_EXPR:
					        {
						  tree _q30 = TREE_OPERAND (gimple_assign_rhs1 (_a3), 0);
						  if ((TREE_CODE (_q30) == SSA_NAME
						       || is_gimple_min_invariant (_q30)))
						    {
						      _q30 = do_valueize (valueize, _q30);
						      switch (TREE_CODE (_q30))
						        {
							case SSA_NAME:
							  if (gimple *_d4 = get_def (valueize, _q30))
							    {
							      if (gcall *_c4 = dyn_cast <gcall *> (_d4))
							        switch (gimple_call_combined_fn (_c4))
								  {
								  case CFN_ADD_OVERFLOW:
								    if (gimple_call_num_args (_c4) == 2)
								      {
									tree _q40 = gimple_call_arg (_c4, 0);
									_q40 = do_valueize (valueize, _q40);
									tree _q41 = gimple_call_arg (_c4, 1);
									_q41 = do_valueize (valueize, _q41);
									if (tree_swap_operands_p (_q40, _q41))
									  std::swap (_q40, _q41);
									if (integer_zerop (_q21))
									  {
									    {
									      tree _p1_pops[1];
									      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
									        {
										  tree _q80 = _p1_pops[0];
										  if ((_q80 == _q40 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q40, 0) && types_match (_q80, _q40)))
										    {
										      switch (TREE_CODE (_p2))
										        {
											case SSA_NAME:
											  if (gimple *_d5 = get_def (valueize, _p2))
											    {
											      if (gassign *_a5 = dyn_cast <gassign *> (_d5))
											        switch (gimple_assign_rhs_code (_a5))
												  {
												  case REALPART_EXPR:
												    {
												      tree _q100 = TREE_OPERAND (gimple_assign_rhs1 (_a5), 0);
												      if ((TREE_CODE (_q100) == SSA_NAME
												           || is_gimple_min_invariant (_q100)))
												        {
													  _q100 = do_valueize (valueize, _q100);
													  if ((_q100 == _q30 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q30, 0) && types_match (_q100, _q30)))
													    {
													      {
														tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q41, _q30 };
														if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
														  {
														    {
														      res_ops[0] = captures[0];
														      res_ops[1] = captures[1];
														      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 76, __FILE__, __LINE__, false);
														      return true;
														    }
														  }
													      }
													    }
												        }
												      break;
												    }
												  default:;
												  }
											    }
											  break;
										        default:;
										        }
										    }
										  if ((_q80 == _q41 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q41, 0) && types_match (_q80, _q41)))
										    {
										      switch (TREE_CODE (_p2))
										        {
											case SSA_NAME:
											  if (gimple *_d5 = get_def (valueize, _p2))
											    {
											      if (gassign *_a5 = dyn_cast <gassign *> (_d5))
											        switch (gimple_assign_rhs_code (_a5))
												  {
												  case REALPART_EXPR:
												    {
												      tree _q100 = TREE_OPERAND (gimple_assign_rhs1 (_a5), 0);
												      if ((TREE_CODE (_q100) == SSA_NAME
												           || is_gimple_min_invariant (_q100)))
												        {
													  _q100 = do_valueize (valueize, _q100);
													  if ((_q100 == _q30 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q30, 0) && types_match (_q100, _q30)))
													    {
													      {
														tree captures[3] ATTRIBUTE_UNUSED = { _q41, _q40, _q30 };
														if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
														  {
														    {
														      res_ops[0] = captures[0];
														      res_ops[1] = captures[1];
														      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 76, __FILE__, __LINE__, false);
														      return true;
														    }
														  }
													      }
													    }
												        }
												      break;
												    }
												  default:;
												  }
											    }
											  break;
										        default:;
										        }
										    }
									        }
									    }
									  }
								      }
								    break;
								  default:;
								  }
							    }
							  break;
						        default:;
						        }
						    }
					          break;
					        }
					      default:;
					      }
				        }
				      break;
				    default:;
				    }
			          break;
			        }
			      default:;
			      }
		        }
		      break;
		    case LT_EXPR:
		      {
			tree _q20 = TREE_OPERAND (_p0, 0);
			if ((TREE_CODE (_q20) == SSA_NAME
			     || is_gimple_min_invariant (_q20)))
			  {
			    _q20 = do_valueize (valueize, _q20);
			    tree _q21 = TREE_OPERAND (_p0, 1);
			    if ((TREE_CODE (_q21) == SSA_NAME
			         || is_gimple_min_invariant (_q21)))
			      {
				_q21 = do_valueize (valueize, _q21);
				switch (TREE_CODE (_q20))
				  {
				  case SSA_NAME:
				    if (gimple *_d2 = get_def (valueize, _q20))
				      {
					if (gassign *_a2 = dyn_cast <gassign *> (_d2))
					  switch (gimple_assign_rhs_code (_a2))
					    {
					    case BIT_AND_EXPR:
					      {
						tree _q30 = gimple_assign_rhs1 (_a2);
						_q30 = do_valueize (valueize, _q30);
						tree _q31 = gimple_assign_rhs2 (_a2);
						_q31 = do_valueize (valueize, _q31);
						if (tree_swap_operands_p (_q30, _q31))
						  std::swap (_q30, _q31);
						switch (TREE_CODE (_q30))
						  {
						  case SSA_NAME:
						    if (gimple *_d3 = get_def (valueize, _q30))
						      {
							if (gassign *_a3 = dyn_cast <gassign *> (_d3))
							  switch (gimple_assign_rhs_code (_a3))
							    {
							    case BIT_XOR_EXPR:
							      {
								tree _q40 = gimple_assign_rhs1 (_a3);
								_q40 = do_valueize (valueize, _q40);
								tree _q41 = gimple_assign_rhs2 (_a3);
								_q41 = do_valueize (valueize, _q41);
								if (tree_swap_operands_p (_q40, _q41))
								  std::swap (_q40, _q41);
								{
								  tree _q41_pops[1];
								  if (gimple_nop_convert (_q41, _q41_pops, valueize))
								    {
								      tree _q60 = _q41_pops[0];
								      switch (TREE_CODE (_q60))
								        {
									case SSA_NAME:
									  if (gimple *_d4 = get_def (valueize, _q60))
									    {
									      if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									        switch (gimple_assign_rhs_code (_a4))
										  {
										  case PLUS_EXPR:
										    {
										      tree _q70 = gimple_assign_rhs1 (_a4);
										      _q70 = do_valueize (valueize, _q70);
										      tree _q71 = gimple_assign_rhs2 (_a4);
										      _q71 = do_valueize (valueize, _q71);
										      if (tree_swap_operands_p (_q70, _q71))
										        std::swap (_q70, _q71);
										      {
											tree _q70_pops[1];
											if (gimple_nop_convert (_q70, _q70_pops, valueize))
											  {
											    tree _q80 = _q70_pops[0];
											    if ((_q80 == _q40 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q40, 0) && types_match (_q80, _q40)))
											      {
												{
												  tree _q71_pops[1];
												  if (gimple_nop_convert (_q71, _q71_pops, valueize))
												    {
												      tree _q100 = _q71_pops[0];
												      switch (TREE_CODE (_q31))
												        {
													case SSA_NAME:
													  if (gimple *_d5 = get_def (valueize, _q31))
													    {
													      if (gassign *_a5 = dyn_cast <gassign *> (_d5))
													        switch (gimple_assign_rhs_code (_a5))
														  {
														  case BIT_NOT_EXPR:
														    {
														      tree _q120 = gimple_assign_rhs1 (_a5);
														      _q120 = do_valueize (valueize, _q120);
														      switch (TREE_CODE (_q120))
														        {
															case SSA_NAME:
															  if (gimple *_d6 = get_def (valueize, _q120))
															    {
															      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
															        switch (gimple_assign_rhs_code (_a6))
																  {
																  case BIT_XOR_EXPR:
																    {
																      tree _q130 = gimple_assign_rhs1 (_a6);
																      _q130 = do_valueize (valueize, _q130);
																      tree _q131 = gimple_assign_rhs2 (_a6);
																      _q131 = do_valueize (valueize, _q131);
																      if (tree_swap_operands_p (_q130, _q131))
																        std::swap (_q130, _q131);
																      if ((_q130 == _q40 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q40, 0) && types_match (_q130, _q40)))
																	{
																	  if ((_q131 == _q100 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q100, 0) && types_match (_q131, _q100)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  {
																		    tree _p1_pops[1];
																		    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		      {
																			tree _q170 = _p1_pops[0];
																			if ((_q170 == _q40 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q40, 0) && types_match (_q170, _q40)))
																			  {
																			    if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																			      {
																				{
																				  tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																				  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				    {
																				      {
																					res_ops[0] = captures[0];
																					res_ops[1] = captures[1];
																					if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					return true;
																				      }
																				    }
																				}
																			      }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																      if ((_q130 == _q100 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q100, 0) && types_match (_q130, _q100)))
																	{
																	  if ((_q131 == _q40 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q40, 0) && types_match (_q131, _q40)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  {
																		    tree _p1_pops[1];
																		    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		      {
																			tree _q170 = _p1_pops[0];
																			if ((_q170 == _q40 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q40, 0) && types_match (_q170, _q40)))
																			  {
																			    if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																			      {
																				{
																				  tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																				  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				    {
																				      {
																					res_ops[0] = captures[0];
																					res_ops[1] = captures[1];
																					if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					return true;
																				      }
																				    }
																				}
																			      }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																      break;
																    }
																  default:;
																  }
															    }
															  break;
														        default:;
														        }
														      break;
														    }
														  default:;
														  }
													    }
													  break;
												        default:;
												        }
												    }
												}
											      }
											  }
										      }
										      break;
										    }
										  default:;
										  }
									    }
									  break;
								        default:;
								        }
								    }
								}
								{
								  tree _q40_pops[1];
								  if (gimple_nop_convert (_q40, _q40_pops, valueize))
								    {
								      tree _q50 = _q40_pops[0];
								      switch (TREE_CODE (_q50))
								        {
									case SSA_NAME:
									  if (gimple *_d4 = get_def (valueize, _q50))
									    {
									      if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									        switch (gimple_assign_rhs_code (_a4))
										  {
										  case PLUS_EXPR:
										    {
										      tree _q60 = gimple_assign_rhs1 (_a4);
										      _q60 = do_valueize (valueize, _q60);
										      tree _q61 = gimple_assign_rhs2 (_a4);
										      _q61 = do_valueize (valueize, _q61);
										      if (tree_swap_operands_p (_q60, _q61))
										        std::swap (_q60, _q61);
										      {
											tree _q60_pops[1];
											if (gimple_nop_convert (_q60, _q60_pops, valueize))
											  {
											    tree _q70 = _q60_pops[0];
											    switch (TREE_CODE (_q61))
											      {
											      case INTEGER_CST:
											        {
												  if ((_q41 == _q70 && ! TREE_SIDE_EFFECTS (_q41)) || (operand_equal_p (_q41, _q70, 0) && types_match (_q41, _q70)))
												    {
												      switch (TREE_CODE (_q31))
												        {
													case SSA_NAME:
													  if (gimple *_d5 = get_def (valueize, _q31))
													    {
													      if (gassign *_a5 = dyn_cast <gassign *> (_d5))
													        switch (gimple_assign_rhs_code (_a5))
														  {
														  case BIT_XOR_EXPR:
														    {
														      tree _q110 = gimple_assign_rhs1 (_a5);
														      _q110 = do_valueize (valueize, _q110);
														      tree _q111 = gimple_assign_rhs2 (_a5);
														      _q111 = do_valueize (valueize, _q111);
														      if (tree_swap_operands_p (_q110, _q111))
														        std::swap (_q110, _q111);
														      if ((_q110 == _q70 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q70, 0) && types_match (_q110, _q70)))
															{
															  switch (TREE_CODE (_q111))
															    {
															    case INTEGER_CST:
															      {
																if (integer_zerop (_q21))
																  {
																    {
																      tree _p1_pops[1];
																      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																        {
																	  tree _q150 = _p1_pops[0];
																	  if ((_q150 == _q70 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q70, 0) && types_match (_q150, _q70)))
																	    {
																	      if ((_p2 == _q40 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q40, 0) && types_match (_p2, _q40)))
																		{
																		  {
																		    tree captures[4] ATTRIBUTE_UNUSED = { _q70, _q61, _q40, _q111 };
																		    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																		      {
																			if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			  {
																			    {
																			      res_ops[0] = captures[0];
																			      res_ops[1] = captures[1];
																			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																			      return true;
																			    }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																  }
															        break;
															      }
															    default:;
															    }
														        }
														      switch (TREE_CODE (_q110))
														        {
															case INTEGER_CST:
															  {
															    if ((_q111 == _q70 && ! TREE_SIDE_EFFECTS (_q111)) || (operand_equal_p (_q111, _q70, 0) && types_match (_q111, _q70)))
															      {
																if (integer_zerop (_q21))
																  {
																    {
																      tree _p1_pops[1];
																      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																        {
																	  tree _q150 = _p1_pops[0];
																	  if ((_q150 == _q70 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q70, 0) && types_match (_q150, _q70)))
																	    {
																	      if ((_p2 == _q40 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q40, 0) && types_match (_p2, _q40)))
																		{
																		  {
																		    tree captures[4] ATTRIBUTE_UNUSED = { _q70, _q61, _q40, _q110 };
																		    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																		      {
																			if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			  {
																			    {
																			      res_ops[0] = captures[0];
																			      res_ops[1] = captures[1];
																			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																			      return true;
																			    }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																  }
															      }
															    break;
															  }
														        default:;
														        }
														      break;
														    }
														  default:;
														  }
													    }
													  break;
												        default:;
												        }
												    }
											          break;
											        }
											      default:;
											      }
											  {
											    tree _q61_pops[1];
											    if (gimple_nop_convert (_q61, _q61_pops, valueize))
											      {
												tree _q90 = _q61_pops[0];
												if ((_q41 == _q70 && ! TREE_SIDE_EFFECTS (_q41)) || (operand_equal_p (_q41, _q70, 0) && types_match (_q41, _q70)))
												  {
												    switch (TREE_CODE (_q31))
												      {
												      case SSA_NAME:
												        if (gimple *_d5 = get_def (valueize, _q31))
												          {
													    if (gassign *_a5 = dyn_cast <gassign *> (_d5))
													      switch (gimple_assign_rhs_code (_a5))
														{
														case BIT_NOT_EXPR:
														  {
														    tree _q120 = gimple_assign_rhs1 (_a5);
														    _q120 = do_valueize (valueize, _q120);
														    switch (TREE_CODE (_q120))
														      {
														      case SSA_NAME:
														        if (gimple *_d6 = get_def (valueize, _q120))
														          {
															    if (gassign *_a6 = dyn_cast <gassign *> (_d6))
															      switch (gimple_assign_rhs_code (_a6))
																{
																case BIT_XOR_EXPR:
																  {
																    tree _q130 = gimple_assign_rhs1 (_a6);
																    _q130 = do_valueize (valueize, _q130);
																    tree _q131 = gimple_assign_rhs2 (_a6);
																    _q131 = do_valueize (valueize, _q131);
																    if (tree_swap_operands_p (_q130, _q131))
																      std::swap (_q130, _q131);
																    if ((_q130 == _q70 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q70, 0) && types_match (_q130, _q70)))
																      {
																	if ((_q131 == _q90 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q90, 0) && types_match (_q131, _q90)))
																	  {
																	    if (integer_zerop (_q21))
																	      {
																		{
																		  tree _p1_pops[1];
																		  if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		    {
																		      tree _q170 = _p1_pops[0];
																		      if ((_q170 == _q70 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q70, 0) && types_match (_q170, _q70)))
																			{
																			  if ((_p2 == _q40 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q40, 0) && types_match (_p2, _q40)))
																			    {
																			      {
																				tree captures[3] ATTRIBUTE_UNUSED = { _q70, _q90, _q40 };
																				if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				  {
																				    {
																				      res_ops[0] = captures[0];
																				      res_ops[1] = captures[1];
																				      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																				      return true;
																				    }
																				  }
																			      }
																			    }
																		        }
																		    }
																		}
																	      }
																	  }
																      }
																    if ((_q130 == _q90 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q90, 0) && types_match (_q130, _q90)))
																      {
																	if ((_q131 == _q70 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q70, 0) && types_match (_q131, _q70)))
																	  {
																	    if (integer_zerop (_q21))
																	      {
																		{
																		  tree _p1_pops[1];
																		  if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		    {
																		      tree _q170 = _p1_pops[0];
																		      if ((_q170 == _q70 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q70, 0) && types_match (_q170, _q70)))
																			{
																			  if ((_p2 == _q40 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q40, 0) && types_match (_p2, _q40)))
																			    {
																			      {
																				tree captures[3] ATTRIBUTE_UNUSED = { _q70, _q90, _q40 };
																				if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				  {
																				    {
																				      res_ops[0] = captures[0];
																				      res_ops[1] = captures[1];
																				      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																				      return true;
																				    }
																				  }
																			      }
																			    }
																		        }
																		    }
																		}
																	      }
																	  }
																      }
																    break;
																  }
																default:;
																}
														          }
														        break;
														      default:;
														      }
														    break;
														  }
														default:;
														}
												          }
												        break;
												      default:;
												      }
												  }
											      }
											  }
											  }
										      }
										      break;
										    }
										  default:;
										  }
									    }
									  break;
								        default:;
								        }
								    }
								}
								switch (TREE_CODE (_q41))
								  {
								  case INTEGER_CST:
								    {
								      switch (TREE_CODE (_q31))
								        {
									case SSA_NAME:
									  if (gimple *_d4 = get_def (valueize, _q31))
									    {
									      if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									        switch (gimple_assign_rhs_code (_a4))
										  {
										  case BIT_XOR_EXPR:
										    {
										      tree _q70 = gimple_assign_rhs1 (_a4);
										      _q70 = do_valueize (valueize, _q70);
										      tree _q71 = gimple_assign_rhs2 (_a4);
										      _q71 = do_valueize (valueize, _q71);
										      if (tree_swap_operands_p (_q70, _q71))
										        std::swap (_q70, _q71);
										      if ((_q70 == _q40 && ! TREE_SIDE_EFFECTS (_q70)) || (operand_equal_p (_q70, _q40, 0) && types_match (_q70, _q40)))
											{
											  {
											    tree _q71_pops[1];
											    if (gimple_nop_convert (_q71, _q71_pops, valueize))
											      {
												tree _q90 = _q71_pops[0];
												switch (TREE_CODE (_q90))
												  {
												  case SSA_NAME:
												    if (gimple *_d5 = get_def (valueize, _q90))
												      {
													if (gassign *_a5 = dyn_cast <gassign *> (_d5))
													  switch (gimple_assign_rhs_code (_a5))
													    {
													    case PLUS_EXPR:
													      {
														tree _q100 = gimple_assign_rhs1 (_a5);
														_q100 = do_valueize (valueize, _q100);
														tree _q101 = gimple_assign_rhs2 (_a5);
														_q101 = do_valueize (valueize, _q101);
														if (tree_swap_operands_p (_q100, _q101))
														  std::swap (_q100, _q101);
														{
														  tree _q100_pops[1];
														  if (gimple_nop_convert (_q100, _q100_pops, valueize))
														    {
														      tree _q110 = _q100_pops[0];
														      if ((_q110 == _q40 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q40, 0) && types_match (_q110, _q40)))
															{
															  switch (TREE_CODE (_q101))
															    {
															    case INTEGER_CST:
															      {
																if (integer_zerop (_q21))
																  {
																    {
																      tree _p1_pops[1];
																      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																        {
																	  tree _q150 = _p1_pops[0];
																	  if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																	    {
																	      if ((_p2 == _q71 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q71, 0) && types_match (_p2, _q71)))
																		{
																		  {
																		    tree captures[4] ATTRIBUTE_UNUSED = { _q40, _q101, _q71, _q41 };
																		    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																		      {
																			if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			  {
																			    {
																			      res_ops[0] = captures[0];
																			      res_ops[1] = captures[1];
																			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																			      return true;
																			    }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																  }
															        break;
															      }
															    default:;
															    }
														        }
														    }
														}
													        break;
													      }
													    default:;
													    }
												      }
												    break;
											          default:;
											          }
											      }
											  }
										        }
										      break;
										    }
										  default:;
										  }
									    }
									  break;
								        default:;
								        }
								      break;
								    }
							          default:;
							          }
							      {
								tree _q41_pops[1];
								if (gimple_nop_convert (_q41, _q41_pops, valueize))
								  {
								    tree _q60 = _q41_pops[0];
								    switch (TREE_CODE (_q60))
								      {
								      case SSA_NAME:
								        if (gimple *_d4 = get_def (valueize, _q60))
								          {
									    if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									      switch (gimple_assign_rhs_code (_a4))
										{
										case PLUS_EXPR:
										  {
										    tree _q70 = gimple_assign_rhs1 (_a4);
										    _q70 = do_valueize (valueize, _q70);
										    tree _q71 = gimple_assign_rhs2 (_a4);
										    _q71 = do_valueize (valueize, _q71);
										    if (tree_swap_operands_p (_q70, _q71))
										      std::swap (_q70, _q71);
										    {
										      tree _q70_pops[1];
										      if (gimple_nop_convert (_q70, _q70_pops, valueize))
										        {
											  tree _q80 = _q70_pops[0];
											  if ((_q80 == _q40 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q40, 0) && types_match (_q80, _q40)))
											    {
											      switch (TREE_CODE (_q71))
											        {
												case INTEGER_CST:
												  {
												    switch (TREE_CODE (_q31))
												      {
												      case SSA_NAME:
												        if (gimple *_d5 = get_def (valueize, _q31))
												          {
													    if (gassign *_a5 = dyn_cast <gassign *> (_d5))
													      switch (gimple_assign_rhs_code (_a5))
														{
														case BIT_XOR_EXPR:
														  {
														    tree _q110 = gimple_assign_rhs1 (_a5);
														    _q110 = do_valueize (valueize, _q110);
														    tree _q111 = gimple_assign_rhs2 (_a5);
														    _q111 = do_valueize (valueize, _q111);
														    if (tree_swap_operands_p (_q110, _q111))
														      std::swap (_q110, _q111);
														    if ((_q110 == _q40 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q40, 0) && types_match (_q110, _q40)))
														      {
															switch (TREE_CODE (_q111))
															  {
															  case INTEGER_CST:
															    {
															      if (integer_zerop (_q21))
																{
																  {
																    tree _p1_pops[1];
																    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																      {
																	tree _q150 = _p1_pops[0];
																	if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																	  {
																	    if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																	      {
																		{
																		  tree captures[4] ATTRIBUTE_UNUSED = { _q40, _q71, _q41, _q111 };
																		  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																		    {
																		      if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			{
																			  {
																			    res_ops[0] = captures[0];
																			    res_ops[1] = captures[1];
																			    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																			    return true;
																			  }
																			}
																		    }
																		}
																	      }
																	  }
																      }
																  }
															        }
															      break;
															    }
														          default:;
														          }
														      }
														    switch (TREE_CODE (_q110))
														      {
														      case INTEGER_CST:
														        {
															  if ((_q111 == _q40 && ! TREE_SIDE_EFFECTS (_q111)) || (operand_equal_p (_q111, _q40, 0) && types_match (_q111, _q40)))
															    {
															      if (integer_zerop (_q21))
																{
																  {
																    tree _p1_pops[1];
																    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																      {
																	tree _q150 = _p1_pops[0];
																	if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																	  {
																	    if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																	      {
																		{
																		  tree captures[4] ATTRIBUTE_UNUSED = { _q40, _q71, _q41, _q110 };
																		  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																		    {
																		      if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			{
																			  {
																			    res_ops[0] = captures[0];
																			    res_ops[1] = captures[1];
																			    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																			    return true;
																			  }
																			}
																		    }
																		}
																	      }
																	  }
																      }
																  }
															        }
															    }
														          break;
														        }
														      default:;
														      }
														    break;
														  }
														default:;
														}
												          }
												        break;
												      default:;
												      }
												    break;
												  }
											        default:;
											        }
											    }
										        }
										    }
										    break;
										  }
										default:;
										}
								          }
								        break;
								      default:;
								      }
								  }
							      }
								switch (TREE_CODE (_q40))
								  {
								  case INTEGER_CST:
								    {
								      switch (TREE_CODE (_q31))
								        {
									case SSA_NAME:
									  if (gimple *_d4 = get_def (valueize, _q31))
									    {
									      if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									        switch (gimple_assign_rhs_code (_a4))
										  {
										  case BIT_XOR_EXPR:
										    {
										      tree _q70 = gimple_assign_rhs1 (_a4);
										      _q70 = do_valueize (valueize, _q70);
										      tree _q71 = gimple_assign_rhs2 (_a4);
										      _q71 = do_valueize (valueize, _q71);
										      if (tree_swap_operands_p (_q70, _q71))
										        std::swap (_q70, _q71);
										      if ((_q70 == _q41 && ! TREE_SIDE_EFFECTS (_q70)) || (operand_equal_p (_q70, _q41, 0) && types_match (_q70, _q41)))
											{
											  {
											    tree _q71_pops[1];
											    if (gimple_nop_convert (_q71, _q71_pops, valueize))
											      {
												tree _q90 = _q71_pops[0];
												switch (TREE_CODE (_q90))
												  {
												  case SSA_NAME:
												    if (gimple *_d5 = get_def (valueize, _q90))
												      {
													if (gassign *_a5 = dyn_cast <gassign *> (_d5))
													  switch (gimple_assign_rhs_code (_a5))
													    {
													    case PLUS_EXPR:
													      {
														tree _q100 = gimple_assign_rhs1 (_a5);
														_q100 = do_valueize (valueize, _q100);
														tree _q101 = gimple_assign_rhs2 (_a5);
														_q101 = do_valueize (valueize, _q101);
														if (tree_swap_operands_p (_q100, _q101))
														  std::swap (_q100, _q101);
														{
														  tree _q100_pops[1];
														  if (gimple_nop_convert (_q100, _q100_pops, valueize))
														    {
														      tree _q110 = _q100_pops[0];
														      if ((_q110 == _q41 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q41, 0) && types_match (_q110, _q41)))
															{
															  switch (TREE_CODE (_q101))
															    {
															    case INTEGER_CST:
															      {
																if (integer_zerop (_q21))
																  {
																    {
																      tree _p1_pops[1];
																      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																        {
																	  tree _q150 = _p1_pops[0];
																	  if ((_q150 == _q41 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q41, 0) && types_match (_q150, _q41)))
																	    {
																	      if ((_p2 == _q71 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q71, 0) && types_match (_p2, _q71)))
																		{
																		  {
																		    tree captures[4] ATTRIBUTE_UNUSED = { _q41, _q101, _q71, _q40 };
																		    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																		      {
																			if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			  {
																			    {
																			      res_ops[0] = captures[0];
																			      res_ops[1] = captures[1];
																			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																			      return true;
																			    }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																  }
															        break;
															      }
															    default:;
															    }
														        }
														    }
														}
													        break;
													      }
													    default:;
													    }
												      }
												    break;
											          default:;
											          }
											      }
											  }
										        }
										      {
											tree _q70_pops[1];
											if (gimple_nop_convert (_q70, _q70_pops, valueize))
											  {
											    tree _q80 = _q70_pops[0];
											    switch (TREE_CODE (_q80))
											      {
											      case SSA_NAME:
											        if (gimple *_d5 = get_def (valueize, _q80))
											          {
												    if (gassign *_a5 = dyn_cast <gassign *> (_d5))
												      switch (gimple_assign_rhs_code (_a5))
													{
													case PLUS_EXPR:
													  {
													    tree _q90 = gimple_assign_rhs1 (_a5);
													    _q90 = do_valueize (valueize, _q90);
													    tree _q91 = gimple_assign_rhs2 (_a5);
													    _q91 = do_valueize (valueize, _q91);
													    if (tree_swap_operands_p (_q90, _q91))
													      std::swap (_q90, _q91);
													    {
													      tree _q90_pops[1];
													      if (gimple_nop_convert (_q90, _q90_pops, valueize))
													        {
														  tree _q100 = _q90_pops[0];
														  if ((_q100 == _q41 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q41, 0) && types_match (_q100, _q41)))
														    {
														      switch (TREE_CODE (_q91))
														        {
															case INTEGER_CST:
															  {
															    if ((_q71 == _q41 && ! TREE_SIDE_EFFECTS (_q71)) || (operand_equal_p (_q71, _q41, 0) && types_match (_q71, _q41)))
															      {
																if (integer_zerop (_q21))
																  {
																    {
																      tree _p1_pops[1];
																      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																        {
																	  tree _q150 = _p1_pops[0];
																	  if ((_q150 == _q41 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q41, 0) && types_match (_q150, _q41)))
																	    {
																	      if ((_p2 == _q70 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q70, 0) && types_match (_p2, _q70)))
																		{
																		  {
																		    tree captures[4] ATTRIBUTE_UNUSED = { _q41, _q91, _q70, _q40 };
																		    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																		      {
																			if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			  {
																			    {
																			      res_ops[0] = captures[0];
																			      res_ops[1] = captures[1];
																			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																			      return true;
																			    }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																  }
															      }
															    break;
															  }
														        default:;
														        }
														    }
													        }
													    }
													    break;
													  }
													default:;
													}
											          }
											        break;
											      default:;
											      }
											  }
										      }
										      break;
										    }
										  default:;
										  }
									    }
									  break;
								        default:;
								        }
								      break;
								    }
							          default:;
							          }
								switch (TREE_CODE (_q41))
								  {
								  case INTEGER_CST:
								    {
								      switch (TREE_CODE (_q31))
								        {
									case SSA_NAME:
									  if (gimple *_d4 = get_def (valueize, _q31))
									    {
									      if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									        switch (gimple_assign_rhs_code (_a4))
										  {
										  case BIT_XOR_EXPR:
										    {
										      tree _q70 = gimple_assign_rhs1 (_a4);
										      _q70 = do_valueize (valueize, _q70);
										      tree _q71 = gimple_assign_rhs2 (_a4);
										      _q71 = do_valueize (valueize, _q71);
										      if (tree_swap_operands_p (_q70, _q71))
										        std::swap (_q70, _q71);
										      {
											tree _q70_pops[1];
											if (gimple_nop_convert (_q70, _q70_pops, valueize))
											  {
											    tree _q80 = _q70_pops[0];
											    switch (TREE_CODE (_q80))
											      {
											      case SSA_NAME:
											        if (gimple *_d5 = get_def (valueize, _q80))
											          {
												    if (gassign *_a5 = dyn_cast <gassign *> (_d5))
												      switch (gimple_assign_rhs_code (_a5))
													{
													case PLUS_EXPR:
													  {
													    tree _q90 = gimple_assign_rhs1 (_a5);
													    _q90 = do_valueize (valueize, _q90);
													    tree _q91 = gimple_assign_rhs2 (_a5);
													    _q91 = do_valueize (valueize, _q91);
													    if (tree_swap_operands_p (_q90, _q91))
													      std::swap (_q90, _q91);
													    {
													      tree _q90_pops[1];
													      if (gimple_nop_convert (_q90, _q90_pops, valueize))
													        {
														  tree _q100 = _q90_pops[0];
														  if ((_q100 == _q40 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q40, 0) && types_match (_q100, _q40)))
														    {
														      switch (TREE_CODE (_q91))
														        {
															case INTEGER_CST:
															  {
															    if ((_q71 == _q40 && ! TREE_SIDE_EFFECTS (_q71)) || (operand_equal_p (_q71, _q40, 0) && types_match (_q71, _q40)))
															      {
																if (integer_zerop (_q21))
																  {
																    {
																      tree _p1_pops[1];
																      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																        {
																	  tree _q150 = _p1_pops[0];
																	  if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																	    {
																	      if ((_p2 == _q70 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q70, 0) && types_match (_p2, _q70)))
																		{
																		  {
																		    tree captures[4] ATTRIBUTE_UNUSED = { _q40, _q91, _q70, _q41 };
																		    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																		      {
																			if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			  {
																			    {
																			      res_ops[0] = captures[0];
																			      res_ops[1] = captures[1];
																			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																			      return true;
																			    }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																  }
															      }
															    break;
															  }
														        default:;
														        }
														    }
													        }
													    }
													    break;
													  }
													default:;
													}
											          }
											        break;
											      default:;
											      }
											  }
										      }
										      break;
										    }
										  default:;
										  }
									    }
									  break;
								        default:;
								        }
								      break;
								    }
							          default:;
							          }
							        break;
							      }
							    case BIT_NOT_EXPR:
							      {
								tree _q40 = gimple_assign_rhs1 (_a3);
								_q40 = do_valueize (valueize, _q40);
								switch (TREE_CODE (_q40))
								  {
								  case SSA_NAME:
								    if (gimple *_d4 = get_def (valueize, _q40))
								      {
									if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									  switch (gimple_assign_rhs_code (_a4))
									    {
									    case BIT_XOR_EXPR:
									      {
										tree _q50 = gimple_assign_rhs1 (_a4);
										_q50 = do_valueize (valueize, _q50);
										tree _q51 = gimple_assign_rhs2 (_a4);
										_q51 = do_valueize (valueize, _q51);
										if (tree_swap_operands_p (_q50, _q51))
										  std::swap (_q50, _q51);
										switch (TREE_CODE (_q31))
										  {
										  case SSA_NAME:
										    if (gimple *_d5 = get_def (valueize, _q31))
										      {
											if (gassign *_a5 = dyn_cast <gassign *> (_d5))
											  switch (gimple_assign_rhs_code (_a5))
											    {
											    case BIT_XOR_EXPR:
											      {
												tree _q80 = gimple_assign_rhs1 (_a5);
												_q80 = do_valueize (valueize, _q80);
												tree _q81 = gimple_assign_rhs2 (_a5);
												_q81 = do_valueize (valueize, _q81);
												if (tree_swap_operands_p (_q80, _q81))
												  std::swap (_q80, _q81);
												if ((_q80 == _q50 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q50, 0) && types_match (_q80, _q50)))
												  {
												    {
												      tree _q81_pops[1];
												      if (gimple_nop_convert (_q81, _q81_pops, valueize))
												        {
													  tree _q100 = _q81_pops[0];
													  switch (TREE_CODE (_q100))
													    {
													    case SSA_NAME:
													      if (gimple *_d6 = get_def (valueize, _q100))
													        {
														  if (gassign *_a6 = dyn_cast <gassign *> (_d6))
														    switch (gimple_assign_rhs_code (_a6))
														      {
														      case PLUS_EXPR:
														        {
															  tree _q110 = gimple_assign_rhs1 (_a6);
															  _q110 = do_valueize (valueize, _q110);
															  tree _q111 = gimple_assign_rhs2 (_a6);
															  _q111 = do_valueize (valueize, _q111);
															  if (tree_swap_operands_p (_q110, _q111))
															    std::swap (_q110, _q111);
															  {
															    tree _q110_pops[1];
															    if (gimple_nop_convert (_q110, _q110_pops, valueize))
															      {
																tree _q120 = _q110_pops[0];
																if ((_q120 == _q50 && ! TREE_SIDE_EFFECTS (_q120)) || (operand_equal_p (_q120, _q50, 0) && types_match (_q120, _q50)))
																  {
																    {
																      tree _q111_pops[1];
																      if (gimple_nop_convert (_q111, _q111_pops, valueize))
																        {
																	  tree _q140 = _q111_pops[0];
																	  if ((_q140 == _q51 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q51, 0) && types_match (_q140, _q51)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  {
																		    tree _p1_pops[1];
																		    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		      {
																			tree _q170 = _p1_pops[0];
																			if ((_q170 == _q50 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q50, 0) && types_match (_q170, _q50)))
																			  {
																			    if ((_p2 == _q81 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q81, 0) && types_match (_p2, _q81)))
																			      {
																				{
																				  tree captures[3] ATTRIBUTE_UNUSED = { _q50, _q51, _q81 };
																				  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				    {
																				      {
																					res_ops[0] = captures[0];
																					res_ops[1] = captures[1];
																					if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					return true;
																				      }
																				    }
																				}
																			      }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																  }
															      }
															  }
														          break;
														        }
														      default:;
														      }
													        }
													      break;
													    default:;
													    }
												        }
												    }
												  }
												if ((_q80 == _q51 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q51, 0) && types_match (_q80, _q51)))
												  {
												    {
												      tree _q81_pops[1];
												      if (gimple_nop_convert (_q81, _q81_pops, valueize))
												        {
													  tree _q100 = _q81_pops[0];
													  switch (TREE_CODE (_q100))
													    {
													    case SSA_NAME:
													      if (gimple *_d6 = get_def (valueize, _q100))
													        {
														  if (gassign *_a6 = dyn_cast <gassign *> (_d6))
														    switch (gimple_assign_rhs_code (_a6))
														      {
														      case PLUS_EXPR:
														        {
															  tree _q110 = gimple_assign_rhs1 (_a6);
															  _q110 = do_valueize (valueize, _q110);
															  tree _q111 = gimple_assign_rhs2 (_a6);
															  _q111 = do_valueize (valueize, _q111);
															  if (tree_swap_operands_p (_q110, _q111))
															    std::swap (_q110, _q111);
															  {
															    tree _q110_pops[1];
															    if (gimple_nop_convert (_q110, _q110_pops, valueize))
															      {
																tree _q120 = _q110_pops[0];
																if ((_q120 == _q51 && ! TREE_SIDE_EFFECTS (_q120)) || (operand_equal_p (_q120, _q51, 0) && types_match (_q120, _q51)))
																  {
																    {
																      tree _q111_pops[1];
																      if (gimple_nop_convert (_q111, _q111_pops, valueize))
																        {
																	  tree _q140 = _q111_pops[0];
																	  if ((_q140 == _q50 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q50, 0) && types_match (_q140, _q50)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  {
																		    tree _p1_pops[1];
																		    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		      {
																			tree _q170 = _p1_pops[0];
																			if ((_q170 == _q51 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q51, 0) && types_match (_q170, _q51)))
																			  {
																			    if ((_p2 == _q81 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q81, 0) && types_match (_p2, _q81)))
																			      {
																				{
																				  tree captures[3] ATTRIBUTE_UNUSED = { _q51, _q50, _q81 };
																				  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				    {
																				      {
																					res_ops[0] = captures[0];
																					res_ops[1] = captures[1];
																					if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					return true;
																				      }
																				    }
																				}
																			      }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																  }
															      }
															  }
														          break;
														        }
														      default:;
														      }
													        }
													      break;
													    default:;
													    }
												        }
												    }
												  }
												{
												  tree _q80_pops[1];
												  if (gimple_nop_convert (_q80, _q80_pops, valueize))
												    {
												      tree _q90 = _q80_pops[0];
												      switch (TREE_CODE (_q90))
												        {
													case SSA_NAME:
													  if (gimple *_d6 = get_def (valueize, _q90))
													    {
													      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
													        switch (gimple_assign_rhs_code (_a6))
														  {
														  case PLUS_EXPR:
														    {
														      tree _q100 = gimple_assign_rhs1 (_a6);
														      _q100 = do_valueize (valueize, _q100);
														      tree _q101 = gimple_assign_rhs2 (_a6);
														      _q101 = do_valueize (valueize, _q101);
														      if (tree_swap_operands_p (_q100, _q101))
														        std::swap (_q100, _q101);
														      {
															tree _q100_pops[1];
															if (gimple_nop_convert (_q100, _q100_pops, valueize))
															  {
															    tree _q110 = _q100_pops[0];
															    if ((_q110 == _q50 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q50, 0) && types_match (_q110, _q50)))
															      {
																{
																  tree _q101_pops[1];
																  if (gimple_nop_convert (_q101, _q101_pops, valueize))
																    {
																      tree _q130 = _q101_pops[0];
																      if ((_q130 == _q51 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q51, 0) && types_match (_q130, _q51)))
																	{
																	  if ((_q81 == _q50 && ! TREE_SIDE_EFFECTS (_q81)) || (operand_equal_p (_q81, _q50, 0) && types_match (_q81, _q50)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  {
																		    tree _p1_pops[1];
																		    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		      {
																			tree _q170 = _p1_pops[0];
																			if ((_q170 == _q50 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q50, 0) && types_match (_q170, _q50)))
																			  {
																			    if ((_p2 == _q80 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q80, 0) && types_match (_p2, _q80)))
																			      {
																				{
																				  tree captures[3] ATTRIBUTE_UNUSED = { _q50, _q51, _q80 };
																				  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				    {
																				      {
																					res_ops[0] = captures[0];
																					res_ops[1] = captures[1];
																					if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					return true;
																				      }
																				    }
																				}
																			      }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																}
															      }
															    if ((_q110 == _q51 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q51, 0) && types_match (_q110, _q51)))
															      {
																{
																  tree _q101_pops[1];
																  if (gimple_nop_convert (_q101, _q101_pops, valueize))
																    {
																      tree _q130 = _q101_pops[0];
																      if ((_q130 == _q50 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q50, 0) && types_match (_q130, _q50)))
																	{
																	  if ((_q81 == _q51 && ! TREE_SIDE_EFFECTS (_q81)) || (operand_equal_p (_q81, _q51, 0) && types_match (_q81, _q51)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  {
																		    tree _p1_pops[1];
																		    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		      {
																			tree _q170 = _p1_pops[0];
																			if ((_q170 == _q51 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q51, 0) && types_match (_q170, _q51)))
																			  {
																			    if ((_p2 == _q80 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q80, 0) && types_match (_p2, _q80)))
																			      {
																				{
																				  tree captures[3] ATTRIBUTE_UNUSED = { _q51, _q50, _q80 };
																				  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				    {
																				      {
																					res_ops[0] = captures[0];
																					res_ops[1] = captures[1];
																					if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					return true;
																				      }
																				    }
																				}
																			      }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																}
															      }
															  }
														      }
														      break;
														    }
														  default:;
														  }
													    }
													  break;
												        default:;
												        }
												    }
												}
											        break;
											      }
											    default:;
											    }
										      }
										    break;
									          default:;
									          }
									        break;
									      }
									    default:;
									    }
								      }
								    break;
							          default:;
							          }
							        break;
							      }
							    default:;
							    }
						      }
						    break;
					          default:;
					          }
					        break;
					      }
					    default:;
					    }
				      }
				    break;
			          default:;
			          }
			      }
			  }
		        break;
		      }
		    case GE_EXPR:
		      {
			tree _q20 = TREE_OPERAND (_p0, 0);
			if ((TREE_CODE (_q20) == SSA_NAME
			     || is_gimple_min_invariant (_q20)))
			  {
			    _q20 = do_valueize (valueize, _q20);
			    tree _q21 = TREE_OPERAND (_p0, 1);
			    if ((TREE_CODE (_q21) == SSA_NAME
			         || is_gimple_min_invariant (_q21)))
			      {
				_q21 = do_valueize (valueize, _q21);
				switch (TREE_CODE (_q20))
				  {
				  case SSA_NAME:
				    if (gimple *_d2 = get_def (valueize, _q20))
				      {
					if (gassign *_a2 = dyn_cast <gassign *> (_d2))
					  switch (gimple_assign_rhs_code (_a2))
					    {
					    case BIT_AND_EXPR:
					      {
						tree _q30 = gimple_assign_rhs1 (_a2);
						_q30 = do_valueize (valueize, _q30);
						tree _q31 = gimple_assign_rhs2 (_a2);
						_q31 = do_valueize (valueize, _q31);
						if (tree_swap_operands_p (_q30, _q31))
						  std::swap (_q30, _q31);
						switch (TREE_CODE (_q30))
						  {
						  case SSA_NAME:
						    if (gimple *_d3 = get_def (valueize, _q30))
						      {
							if (gassign *_a3 = dyn_cast <gassign *> (_d3))
							  switch (gimple_assign_rhs_code (_a3))
							    {
							    case BIT_XOR_EXPR:
							      {
								tree _q40 = gimple_assign_rhs1 (_a3);
								_q40 = do_valueize (valueize, _q40);
								tree _q41 = gimple_assign_rhs2 (_a3);
								_q41 = do_valueize (valueize, _q41);
								if (tree_swap_operands_p (_q40, _q41))
								  std::swap (_q40, _q41);
								{
								  tree _q41_pops[1];
								  if (gimple_nop_convert (_q41, _q41_pops, valueize))
								    {
								      tree _q60 = _q41_pops[0];
								      switch (TREE_CODE (_q60))
								        {
									case SSA_NAME:
									  if (gimple *_d4 = get_def (valueize, _q60))
									    {
									      if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									        switch (gimple_assign_rhs_code (_a4))
										  {
										  case PLUS_EXPR:
										    {
										      tree _q70 = gimple_assign_rhs1 (_a4);
										      _q70 = do_valueize (valueize, _q70);
										      tree _q71 = gimple_assign_rhs2 (_a4);
										      _q71 = do_valueize (valueize, _q71);
										      if (tree_swap_operands_p (_q70, _q71))
										        std::swap (_q70, _q71);
										      {
											tree _q70_pops[1];
											if (gimple_nop_convert (_q70, _q70_pops, valueize))
											  {
											    tree _q80 = _q70_pops[0];
											    if ((_q80 == _q40 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q40, 0) && types_match (_q80, _q40)))
											      {
												{
												  tree _q71_pops[1];
												  if (gimple_nop_convert (_q71, _q71_pops, valueize))
												    {
												      tree _q100 = _q71_pops[0];
												      switch (TREE_CODE (_q31))
												        {
													case SSA_NAME:
													  if (gimple *_d5 = get_def (valueize, _q31))
													    {
													      if (gassign *_a5 = dyn_cast <gassign *> (_d5))
													        switch (gimple_assign_rhs_code (_a5))
														  {
														  case BIT_NOT_EXPR:
														    {
														      tree _q120 = gimple_assign_rhs1 (_a5);
														      _q120 = do_valueize (valueize, _q120);
														      switch (TREE_CODE (_q120))
														        {
															case SSA_NAME:
															  if (gimple *_d6 = get_def (valueize, _q120))
															    {
															      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
															        switch (gimple_assign_rhs_code (_a6))
																  {
																  case BIT_XOR_EXPR:
																    {
																      tree _q130 = gimple_assign_rhs1 (_a6);
																      _q130 = do_valueize (valueize, _q130);
																      tree _q131 = gimple_assign_rhs2 (_a6);
																      _q131 = do_valueize (valueize, _q131);
																      if (tree_swap_operands_p (_q130, _q131))
																        std::swap (_q130, _q131);
																      if ((_q130 == _q40 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q40, 0) && types_match (_q130, _q40)))
																	{
																	  if ((_q131 == _q100 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q100, 0) && types_match (_q131, _q100)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  if ((_p1 == _q41 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q41, 0) && types_match (_p1, _q41)))
																		    {
																		      switch (TREE_CODE (_p2))
																		        {
																			case SSA_NAME:
																			  if (gimple *_d7 = get_def (valueize, _p2))
																			    {
																			      if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																			        switch (gimple_assign_rhs_code (_a7))
																				  {
																				  case BIT_XOR_EXPR:
																				    {
																				      tree _q180 = gimple_assign_rhs1 (_a7);
																				      _q180 = do_valueize (valueize, _q180);
																				      tree _q181 = gimple_assign_rhs2 (_a7);
																				      _q181 = do_valueize (valueize, _q181);
																				      if (tree_swap_operands_p (_q180, _q181))
																				        std::swap (_q180, _q181);
																				      switch (TREE_CODE (_q180))
																				        {
																					case SSA_NAME:
																					  if (gimple *_d8 = get_def (valueize, _q180))
																					    {
																					      if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																					        switch (gimple_assign_rhs_code (_a8))
																						  {
																						  case NEGATE_EXPR:
																						    {
																						      tree _q190 = gimple_assign_rhs1 (_a8);
																						      _q190 = do_valueize (valueize, _q190);
																						      switch (TREE_CODE (_q190))
																						        {
																							case SSA_NAME:
																							  if (gimple *_d9 = get_def (valueize, _q190))
																							    {
																							      if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																							        switch (gimple_assign_rhs_code (_a9))
																								  {
																								  CASE_CONVERT:
																								    {
																								      tree _q200 = gimple_assign_rhs1 (_a9);
																								      _q200 = do_valueize (valueize, _q200);
																								      switch (TREE_CODE (_q200))
																								        {
																									case SSA_NAME:
																									  if (gimple *_d10 = get_def (valueize, _q200))
																									    {
																									      if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																									        switch (gimple_assign_rhs_code (_a10))
																										  {
																										  case LT_EXPR:
																										    {
																										      tree _q210 = gimple_assign_rhs1 (_a10);
																										      _q210 = do_valueize (valueize, _q210);
																										      tree _q211 = gimple_assign_rhs2 (_a10);
																										      _q211 = do_valueize (valueize, _q211);
																										      if ((_q210 == _q40 && ! TREE_SIDE_EFFECTS (_q210)) || (operand_equal_p (_q210, _q40, 0) && types_match (_q210, _q40)))
																											{
																											  if (integer_zerop (_q211))
																											    {
																											      if (gimple_max_value (_q181, valueize))
																												{
																												  {
																												    tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																												    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												      {
																													{
																													  res_ops[0] = captures[0];
																													  res_ops[1] = captures[1];
																													  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													  return true;
																													}
																												      }
																												  }
																											        }
																											    }
																										        }
																										      break;
																										    }
																										  default:;
																										  }
																									    }
																									  break;
																								        default:;
																								        }
																								      break;
																								    }
																								  default:;
																								  }
																							    }
																							  break;
																						        default:;
																						        }
																						      break;
																						    }
																						  default:;
																						  }
																					    }
																					  break;
																				        default:;
																				        }
																				    if (gimple_max_value (_q180, valueize))
																				      {
																					switch (TREE_CODE (_q181))
																					  {
																					  case SSA_NAME:
																					    if (gimple *_d8 = get_def (valueize, _q181))
																					      {
																						if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																						  switch (gimple_assign_rhs_code (_a8))
																						    {
																						    case NEGATE_EXPR:
																						      {
																							tree _q200 = gimple_assign_rhs1 (_a8);
																							_q200 = do_valueize (valueize, _q200);
																							switch (TREE_CODE (_q200))
																							  {
																							  case SSA_NAME:
																							    if (gimple *_d9 = get_def (valueize, _q200))
																							      {
																								if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																								  switch (gimple_assign_rhs_code (_a9))
																								    {
																								    CASE_CONVERT:
																								      {
																									tree _q210 = gimple_assign_rhs1 (_a9);
																									_q210 = do_valueize (valueize, _q210);
																									switch (TREE_CODE (_q210))
																									  {
																									  case SSA_NAME:
																									    if (gimple *_d10 = get_def (valueize, _q210))
																									      {
																										if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																										  switch (gimple_assign_rhs_code (_a10))
																										    {
																										    case LT_EXPR:
																										      {
																											tree _q220 = gimple_assign_rhs1 (_a10);
																											_q220 = do_valueize (valueize, _q220);
																											tree _q221 = gimple_assign_rhs2 (_a10);
																											_q221 = do_valueize (valueize, _q221);
																											if ((_q220 == _q40 && ! TREE_SIDE_EFFECTS (_q220)) || (operand_equal_p (_q220, _q40, 0) && types_match (_q220, _q40)))
																											  {
																											    if (integer_zerop (_q221))
																											      {
																												{
																												  tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																												  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												    {
																												      {
																													res_ops[0] = captures[0];
																													res_ops[1] = captures[1];
																													if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													return true;
																												      }
																												    }
																												}
																											      }
																											  }
																										        break;
																										      }
																										    default:;
																										    }
																									      }
																									    break;
																								          default:;
																								          }
																								        break;
																								      }
																								    default:;
																								    }
																							      }
																							    break;
																						          default:;
																						          }
																						        break;
																						      }
																						    default:;
																						    }
																					      }
																					    break;
																				          default:;
																				          }
																				      }
																				      break;
																				    }
																				  default:;
																				  }
																			    }
																			  break;
																		        default:;
																		        }
																		    }
																	        }
																	    }
																        }
																      if ((_q130 == _q100 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q100, 0) && types_match (_q130, _q100)))
																	{
																	  if ((_q131 == _q40 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q40, 0) && types_match (_q131, _q40)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  if ((_p1 == _q41 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q41, 0) && types_match (_p1, _q41)))
																		    {
																		      switch (TREE_CODE (_p2))
																		        {
																			case SSA_NAME:
																			  if (gimple *_d7 = get_def (valueize, _p2))
																			    {
																			      if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																			        switch (gimple_assign_rhs_code (_a7))
																				  {
																				  case BIT_XOR_EXPR:
																				    {
																				      tree _q180 = gimple_assign_rhs1 (_a7);
																				      _q180 = do_valueize (valueize, _q180);
																				      tree _q181 = gimple_assign_rhs2 (_a7);
																				      _q181 = do_valueize (valueize, _q181);
																				      if (tree_swap_operands_p (_q180, _q181))
																				        std::swap (_q180, _q181);
																				      switch (TREE_CODE (_q180))
																				        {
																					case SSA_NAME:
																					  if (gimple *_d8 = get_def (valueize, _q180))
																					    {
																					      if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																					        switch (gimple_assign_rhs_code (_a8))
																						  {
																						  case NEGATE_EXPR:
																						    {
																						      tree _q190 = gimple_assign_rhs1 (_a8);
																						      _q190 = do_valueize (valueize, _q190);
																						      switch (TREE_CODE (_q190))
																						        {
																							case SSA_NAME:
																							  if (gimple *_d9 = get_def (valueize, _q190))
																							    {
																							      if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																							        switch (gimple_assign_rhs_code (_a9))
																								  {
																								  CASE_CONVERT:
																								    {
																								      tree _q200 = gimple_assign_rhs1 (_a9);
																								      _q200 = do_valueize (valueize, _q200);
																								      switch (TREE_CODE (_q200))
																								        {
																									case SSA_NAME:
																									  if (gimple *_d10 = get_def (valueize, _q200))
																									    {
																									      if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																									        switch (gimple_assign_rhs_code (_a10))
																										  {
																										  case LT_EXPR:
																										    {
																										      tree _q210 = gimple_assign_rhs1 (_a10);
																										      _q210 = do_valueize (valueize, _q210);
																										      tree _q211 = gimple_assign_rhs2 (_a10);
																										      _q211 = do_valueize (valueize, _q211);
																										      if ((_q210 == _q40 && ! TREE_SIDE_EFFECTS (_q210)) || (operand_equal_p (_q210, _q40, 0) && types_match (_q210, _q40)))
																											{
																											  if (integer_zerop (_q211))
																											    {
																											      if (gimple_max_value (_q181, valueize))
																												{
																												  {
																												    tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																												    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												      {
																													{
																													  res_ops[0] = captures[0];
																													  res_ops[1] = captures[1];
																													  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													  return true;
																													}
																												      }
																												  }
																											        }
																											    }
																										        }
																										      break;
																										    }
																										  default:;
																										  }
																									    }
																									  break;
																								        default:;
																								        }
																								      break;
																								    }
																								  default:;
																								  }
																							    }
																							  break;
																						        default:;
																						        }
																						      break;
																						    }
																						  default:;
																						  }
																					    }
																					  break;
																				        default:;
																				        }
																				    if (gimple_max_value (_q180, valueize))
																				      {
																					switch (TREE_CODE (_q181))
																					  {
																					  case SSA_NAME:
																					    if (gimple *_d8 = get_def (valueize, _q181))
																					      {
																						if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																						  switch (gimple_assign_rhs_code (_a8))
																						    {
																						    case NEGATE_EXPR:
																						      {
																							tree _q200 = gimple_assign_rhs1 (_a8);
																							_q200 = do_valueize (valueize, _q200);
																							switch (TREE_CODE (_q200))
																							  {
																							  case SSA_NAME:
																							    if (gimple *_d9 = get_def (valueize, _q200))
																							      {
																								if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																								  switch (gimple_assign_rhs_code (_a9))
																								    {
																								    CASE_CONVERT:
																								      {
																									tree _q210 = gimple_assign_rhs1 (_a9);
																									_q210 = do_valueize (valueize, _q210);
																									switch (TREE_CODE (_q210))
																									  {
																									  case SSA_NAME:
																									    if (gimple *_d10 = get_def (valueize, _q210))
																									      {
																										if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																										  switch (gimple_assign_rhs_code (_a10))
																										    {
																										    case LT_EXPR:
																										      {
																											tree _q220 = gimple_assign_rhs1 (_a10);
																											_q220 = do_valueize (valueize, _q220);
																											tree _q221 = gimple_assign_rhs2 (_a10);
																											_q221 = do_valueize (valueize, _q221);
																											if ((_q220 == _q40 && ! TREE_SIDE_EFFECTS (_q220)) || (operand_equal_p (_q220, _q40, 0) && types_match (_q220, _q40)))
																											  {
																											    if (integer_zerop (_q221))
																											      {
																												{
																												  tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																												  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												    {
																												      {
																													res_ops[0] = captures[0];
																													res_ops[1] = captures[1];
																													if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													return true;
																												      }
																												    }
																												}
																											      }
																											  }
																										        break;
																										      }
																										    default:;
																										    }
																									      }
																									    break;
																								          default:;
																								          }
																								        break;
																								      }
																								    default:;
																								    }
																							      }
																							    break;
																						          default:;
																						          }
																						        break;
																						      }
																						    default:;
																						    }
																					      }
																					    break;
																				          default:;
																				          }
																				      }
																				      break;
																				    }
																				  default:;
																				  }
																			    }
																			  break;
																		        default:;
																		        }
																		    }
																	        }
																	    }
																        }
																      break;
																    }
																  default:;
																  }
															    }
															  break;
														        default:;
														        }
														      break;
														    }
														  default:;
														  }
													    }
													  break;
												        default:;
												        }
												    }
												}
											      }
											  }
										      }
										      break;
										    }
										  default:;
										  }
									    }
									  break;
								        default:;
								        }
								    }
								}
							        break;
							      }
							    case BIT_NOT_EXPR:
							      {
								tree _q40 = gimple_assign_rhs1 (_a3);
								_q40 = do_valueize (valueize, _q40);
								switch (TREE_CODE (_q40))
								  {
								  case SSA_NAME:
								    if (gimple *_d4 = get_def (valueize, _q40))
								      {
									if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									  switch (gimple_assign_rhs_code (_a4))
									    {
									    case BIT_XOR_EXPR:
									      {
										tree _q50 = gimple_assign_rhs1 (_a4);
										_q50 = do_valueize (valueize, _q50);
										tree _q51 = gimple_assign_rhs2 (_a4);
										_q51 = do_valueize (valueize, _q51);
										if (tree_swap_operands_p (_q50, _q51))
										  std::swap (_q50, _q51);
										switch (TREE_CODE (_q31))
										  {
										  case SSA_NAME:
										    if (gimple *_d5 = get_def (valueize, _q31))
										      {
											if (gassign *_a5 = dyn_cast <gassign *> (_d5))
											  switch (gimple_assign_rhs_code (_a5))
											    {
											    case BIT_XOR_EXPR:
											      {
												tree _q80 = gimple_assign_rhs1 (_a5);
												_q80 = do_valueize (valueize, _q80);
												tree _q81 = gimple_assign_rhs2 (_a5);
												_q81 = do_valueize (valueize, _q81);
												if (tree_swap_operands_p (_q80, _q81))
												  std::swap (_q80, _q81);
												if ((_q80 == _q50 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q50, 0) && types_match (_q80, _q50)))
												  {
												    {
												      tree _q81_pops[1];
												      if (gimple_nop_convert (_q81, _q81_pops, valueize))
												        {
													  tree _q100 = _q81_pops[0];
													  switch (TREE_CODE (_q100))
													    {
													    case SSA_NAME:
													      if (gimple *_d6 = get_def (valueize, _q100))
													        {
														  if (gassign *_a6 = dyn_cast <gassign *> (_d6))
														    switch (gimple_assign_rhs_code (_a6))
														      {
														      case PLUS_EXPR:
														        {
															  tree _q110 = gimple_assign_rhs1 (_a6);
															  _q110 = do_valueize (valueize, _q110);
															  tree _q111 = gimple_assign_rhs2 (_a6);
															  _q111 = do_valueize (valueize, _q111);
															  if (tree_swap_operands_p (_q110, _q111))
															    std::swap (_q110, _q111);
															  {
															    tree _q110_pops[1];
															    if (gimple_nop_convert (_q110, _q110_pops, valueize))
															      {
																tree _q120 = _q110_pops[0];
																if ((_q120 == _q50 && ! TREE_SIDE_EFFECTS (_q120)) || (operand_equal_p (_q120, _q50, 0) && types_match (_q120, _q50)))
																  {
																    {
																      tree _q111_pops[1];
																      if (gimple_nop_convert (_q111, _q111_pops, valueize))
																        {
																	  tree _q140 = _q111_pops[0];
																	  if ((_q140 == _q51 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q51, 0) && types_match (_q140, _q51)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  if ((_p1 == _q81 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q81, 0) && types_match (_p1, _q81)))
																		    {
																		      switch (TREE_CODE (_p2))
																		        {
																			case SSA_NAME:
																			  if (gimple *_d7 = get_def (valueize, _p2))
																			    {
																			      if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																			        switch (gimple_assign_rhs_code (_a7))
																				  {
																				  case BIT_XOR_EXPR:
																				    {
																				      tree _q180 = gimple_assign_rhs1 (_a7);
																				      _q180 = do_valueize (valueize, _q180);
																				      tree _q181 = gimple_assign_rhs2 (_a7);
																				      _q181 = do_valueize (valueize, _q181);
																				      if (tree_swap_operands_p (_q180, _q181))
																				        std::swap (_q180, _q181);
																				      switch (TREE_CODE (_q180))
																				        {
																					case SSA_NAME:
																					  if (gimple *_d8 = get_def (valueize, _q180))
																					    {
																					      if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																					        switch (gimple_assign_rhs_code (_a8))
																						  {
																						  case NEGATE_EXPR:
																						    {
																						      tree _q190 = gimple_assign_rhs1 (_a8);
																						      _q190 = do_valueize (valueize, _q190);
																						      switch (TREE_CODE (_q190))
																						        {
																							case SSA_NAME:
																							  if (gimple *_d9 = get_def (valueize, _q190))
																							    {
																							      if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																							        switch (gimple_assign_rhs_code (_a9))
																								  {
																								  CASE_CONVERT:
																								    {
																								      tree _q200 = gimple_assign_rhs1 (_a9);
																								      _q200 = do_valueize (valueize, _q200);
																								      switch (TREE_CODE (_q200))
																								        {
																									case SSA_NAME:
																									  if (gimple *_d10 = get_def (valueize, _q200))
																									    {
																									      if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																									        switch (gimple_assign_rhs_code (_a10))
																										  {
																										  case LT_EXPR:
																										    {
																										      tree _q210 = gimple_assign_rhs1 (_a10);
																										      _q210 = do_valueize (valueize, _q210);
																										      tree _q211 = gimple_assign_rhs2 (_a10);
																										      _q211 = do_valueize (valueize, _q211);
																										      if ((_q210 == _q50 && ! TREE_SIDE_EFFECTS (_q210)) || (operand_equal_p (_q210, _q50, 0) && types_match (_q210, _q50)))
																											{
																											  if (integer_zerop (_q211))
																											    {
																											      if (gimple_max_value (_q181, valueize))
																												{
																												  {
																												    tree captures[3] ATTRIBUTE_UNUSED = { _q50, _q51, _q81 };
																												    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												      {
																													{
																													  res_ops[0] = captures[0];
																													  res_ops[1] = captures[1];
																													  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													  return true;
																													}
																												      }
																												  }
																											        }
																											    }
																										        }
																										      break;
																										    }
																										  default:;
																										  }
																									    }
																									  break;
																								        default:;
																								        }
																								      break;
																								    }
																								  default:;
																								  }
																							    }
																							  break;
																						        default:;
																						        }
																						      break;
																						    }
																						  default:;
																						  }
																					    }
																					  break;
																				        default:;
																				        }
																				    if (gimple_max_value (_q180, valueize))
																				      {
																					switch (TREE_CODE (_q181))
																					  {
																					  case SSA_NAME:
																					    if (gimple *_d8 = get_def (valueize, _q181))
																					      {
																						if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																						  switch (gimple_assign_rhs_code (_a8))
																						    {
																						    case NEGATE_EXPR:
																						      {
																							tree _q200 = gimple_assign_rhs1 (_a8);
																							_q200 = do_valueize (valueize, _q200);
																							switch (TREE_CODE (_q200))
																							  {
																							  case SSA_NAME:
																							    if (gimple *_d9 = get_def (valueize, _q200))
																							      {
																								if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																								  switch (gimple_assign_rhs_code (_a9))
																								    {
																								    CASE_CONVERT:
																								      {
																									tree _q210 = gimple_assign_rhs1 (_a9);
																									_q210 = do_valueize (valueize, _q210);
																									switch (TREE_CODE (_q210))
																									  {
																									  case SSA_NAME:
																									    if (gimple *_d10 = get_def (valueize, _q210))
																									      {
																										if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																										  switch (gimple_assign_rhs_code (_a10))
																										    {
																										    case LT_EXPR:
																										      {
																											tree _q220 = gimple_assign_rhs1 (_a10);
																											_q220 = do_valueize (valueize, _q220);
																											tree _q221 = gimple_assign_rhs2 (_a10);
																											_q221 = do_valueize (valueize, _q221);
																											if ((_q220 == _q50 && ! TREE_SIDE_EFFECTS (_q220)) || (operand_equal_p (_q220, _q50, 0) && types_match (_q220, _q50)))
																											  {
																											    if (integer_zerop (_q221))
																											      {
																												{
																												  tree captures[3] ATTRIBUTE_UNUSED = { _q50, _q51, _q81 };
																												  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												    {
																												      {
																													res_ops[0] = captures[0];
																													res_ops[1] = captures[1];
																													if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													return true;
																												      }
																												    }
																												}
																											      }
																											  }
																										        break;
																										      }
																										    default:;
																										    }
																									      }
																									    break;
																								          default:;
																								          }
																								        break;
																								      }
																								    default:;
																								    }
																							      }
																							    break;
																						          default:;
																						          }
																						        break;
																						      }
																						    default:;
																						    }
																					      }
																					    break;
																				          default:;
																				          }
																				      }
																				      break;
																				    }
																				  default:;
																				  }
																			    }
																			  break;
																		        default:;
																		        }
																		    }
																	        }
																	    }
																        }
																    }
																  }
															      }
															  }
														          break;
														        }
														      default:;
														      }
													        }
													      break;
													    default:;
													    }
												        }
												    }
												  }
												if ((_q80 == _q51 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q51, 0) && types_match (_q80, _q51)))
												  {
												    {
												      tree _q81_pops[1];
												      if (gimple_nop_convert (_q81, _q81_pops, valueize))
												        {
													  tree _q100 = _q81_pops[0];
													  switch (TREE_CODE (_q100))
													    {
													    case SSA_NAME:
													      if (gimple *_d6 = get_def (valueize, _q100))
													        {
														  if (gassign *_a6 = dyn_cast <gassign *> (_d6))
														    switch (gimple_assign_rhs_code (_a6))
														      {
														      case PLUS_EXPR:
														        {
															  tree _q110 = gimple_assign_rhs1 (_a6);
															  _q110 = do_valueize (valueize, _q110);
															  tree _q111 = gimple_assign_rhs2 (_a6);
															  _q111 = do_valueize (valueize, _q111);
															  if (tree_swap_operands_p (_q110, _q111))
															    std::swap (_q110, _q111);
															  {
															    tree _q110_pops[1];
															    if (gimple_nop_convert (_q110, _q110_pops, valueize))
															      {
																tree _q120 = _q110_pops[0];
																if ((_q120 == _q51 && ! TREE_SIDE_EFFECTS (_q120)) || (operand_equal_p (_q120, _q51, 0) && types_match (_q120, _q51)))
																  {
																    {
																      tree _q111_pops[1];
																      if (gimple_nop_convert (_q111, _q111_pops, valueize))
																        {
																	  tree _q140 = _q111_pops[0];
																	  if ((_q140 == _q50 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q50, 0) && types_match (_q140, _q50)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  if ((_p1 == _q81 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q81, 0) && types_match (_p1, _q81)))
																		    {
																		      switch (TREE_CODE (_p2))
																		        {
																			case SSA_NAME:
																			  if (gimple *_d7 = get_def (valueize, _p2))
																			    {
																			      if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																			        switch (gimple_assign_rhs_code (_a7))
																				  {
																				  case BIT_XOR_EXPR:
																				    {
																				      tree _q180 = gimple_assign_rhs1 (_a7);
																				      _q180 = do_valueize (valueize, _q180);
																				      tree _q181 = gimple_assign_rhs2 (_a7);
																				      _q181 = do_valueize (valueize, _q181);
																				      if (tree_swap_operands_p (_q180, _q181))
																				        std::swap (_q180, _q181);
																				      switch (TREE_CODE (_q180))
																				        {
																					case SSA_NAME:
																					  if (gimple *_d8 = get_def (valueize, _q180))
																					    {
																					      if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																					        switch (gimple_assign_rhs_code (_a8))
																						  {
																						  case NEGATE_EXPR:
																						    {
																						      tree _q190 = gimple_assign_rhs1 (_a8);
																						      _q190 = do_valueize (valueize, _q190);
																						      switch (TREE_CODE (_q190))
																						        {
																							case SSA_NAME:
																							  if (gimple *_d9 = get_def (valueize, _q190))
																							    {
																							      if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																							        switch (gimple_assign_rhs_code (_a9))
																								  {
																								  CASE_CONVERT:
																								    {
																								      tree _q200 = gimple_assign_rhs1 (_a9);
																								      _q200 = do_valueize (valueize, _q200);
																								      switch (TREE_CODE (_q200))
																								        {
																									case SSA_NAME:
																									  if (gimple *_d10 = get_def (valueize, _q200))
																									    {
																									      if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																									        switch (gimple_assign_rhs_code (_a10))
																										  {
																										  case LT_EXPR:
																										    {
																										      tree _q210 = gimple_assign_rhs1 (_a10);
																										      _q210 = do_valueize (valueize, _q210);
																										      tree _q211 = gimple_assign_rhs2 (_a10);
																										      _q211 = do_valueize (valueize, _q211);
																										      if ((_q210 == _q51 && ! TREE_SIDE_EFFECTS (_q210)) || (operand_equal_p (_q210, _q51, 0) && types_match (_q210, _q51)))
																											{
																											  if (integer_zerop (_q211))
																											    {
																											      if (gimple_max_value (_q181, valueize))
																												{
																												  {
																												    tree captures[3] ATTRIBUTE_UNUSED = { _q51, _q50, _q81 };
																												    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												      {
																													{
																													  res_ops[0] = captures[0];
																													  res_ops[1] = captures[1];
																													  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													  return true;
																													}
																												      }
																												  }
																											        }
																											    }
																										        }
																										      break;
																										    }
																										  default:;
																										  }
																									    }
																									  break;
																								        default:;
																								        }
																								      break;
																								    }
																								  default:;
																								  }
																							    }
																							  break;
																						        default:;
																						        }
																						      break;
																						    }
																						  default:;
																						  }
																					    }
																					  break;
																				        default:;
																				        }
																				    if (gimple_max_value (_q180, valueize))
																				      {
																					switch (TREE_CODE (_q181))
																					  {
																					  case SSA_NAME:
																					    if (gimple *_d8 = get_def (valueize, _q181))
																					      {
																						if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																						  switch (gimple_assign_rhs_code (_a8))
																						    {
																						    case NEGATE_EXPR:
																						      {
																							tree _q200 = gimple_assign_rhs1 (_a8);
																							_q200 = do_valueize (valueize, _q200);
																							switch (TREE_CODE (_q200))
																							  {
																							  case SSA_NAME:
																							    if (gimple *_d9 = get_def (valueize, _q200))
																							      {
																								if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																								  switch (gimple_assign_rhs_code (_a9))
																								    {
																								    CASE_CONVERT:
																								      {
																									tree _q210 = gimple_assign_rhs1 (_a9);
																									_q210 = do_valueize (valueize, _q210);
																									switch (TREE_CODE (_q210))
																									  {
																									  case SSA_NAME:
																									    if (gimple *_d10 = get_def (valueize, _q210))
																									      {
																										if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																										  switch (gimple_assign_rhs_code (_a10))
																										    {
																										    case LT_EXPR:
																										      {
																											tree _q220 = gimple_assign_rhs1 (_a10);
																											_q220 = do_valueize (valueize, _q220);
																											tree _q221 = gimple_assign_rhs2 (_a10);
																											_q221 = do_valueize (valueize, _q221);
																											if ((_q220 == _q51 && ! TREE_SIDE_EFFECTS (_q220)) || (operand_equal_p (_q220, _q51, 0) && types_match (_q220, _q51)))
																											  {
																											    if (integer_zerop (_q221))
																											      {
																												{
																												  tree captures[3] ATTRIBUTE_UNUSED = { _q51, _q50, _q81 };
																												  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												    {
																												      {
																													res_ops[0] = captures[0];
																													res_ops[1] = captures[1];
																													if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													return true;
																												      }
																												    }
																												}
																											      }
																											  }
																										        break;
																										      }
																										    default:;
																										    }
																									      }
																									    break;
																								          default:;
																								          }
																								        break;
																								      }
																								    default:;
																								    }
																							      }
																							    break;
																						          default:;
																						          }
																						        break;
																						      }
																						    default:;
																						    }
																					      }
																					    break;
																				          default:;
																				          }
																				      }
																				      break;
																				    }
																				  default:;
																				  }
																			    }
																			  break;
																		        default:;
																		        }
																		    }
																	        }
																	    }
																        }
																    }
																  }
															      }
															  }
														          break;
														        }
														      default:;
														      }
													        }
													      break;
													    default:;
													    }
												        }
												    }
												  }
											        break;
											      }
											    default:;
											    }
										      }
										    break;
									          default:;
									          }
									        break;
									      }
									    default:;
									    }
								      }
								    break;
							          default:;
							          }
							        break;
							      }
							    default:;
							    }
						      }
						    break;
					          default:;
					          }
					        break;
					      }
					    default:;
					    }
				      }
				    break;
			          default:;
			          }
			      }
			  }
		        break;
		      }
		    case BIT_AND_EXPR:
		      {
			tree _q20 = TREE_OPERAND (_p0, 0);
			if ((TREE_CODE (_q20) == SSA_NAME
			     || is_gimple_min_invariant (_q20)))
			  {
			    _q20 = do_valueize (valueize, _q20);
			    tree _q21 = TREE_OPERAND (_p0, 1);
			    if ((TREE_CODE (_q21) == SSA_NAME
			         || is_gimple_min_invariant (_q21)))
			      {
				_q21 = do_valueize (valueize, _q21);
				if (tree_swap_operands_p (_q20, _q21))
				  std::swap (_q20, _q21);
				switch (TREE_CODE (_q20))
				  {
				  case SSA_NAME:
				    if (gimple *_d2 = get_def (valueize, _q20))
				      {
					if (gassign *_a2 = dyn_cast <gassign *> (_d2))
					  switch (gimple_assign_rhs_code (_a2))
					    {
					    case LT_EXPR:
					      {
						tree _q30 = gimple_assign_rhs1 (_a2);
						_q30 = do_valueize (valueize, _q30);
						tree _q31 = gimple_assign_rhs2 (_a2);
						_q31 = do_valueize (valueize, _q31);
						switch (TREE_CODE (_q30))
						  {
						  case SSA_NAME:
						    if (gimple *_d3 = get_def (valueize, _q30))
						      {
							if (gassign *_a3 = dyn_cast <gassign *> (_d3))
							  switch (gimple_assign_rhs_code (_a3))
							    {
							    case BIT_XOR_EXPR:
							      {
								tree _q40 = gimple_assign_rhs1 (_a3);
								_q40 = do_valueize (valueize, _q40);
								tree _q41 = gimple_assign_rhs2 (_a3);
								_q41 = do_valueize (valueize, _q41);
								if (tree_swap_operands_p (_q40, _q41))
								  std::swap (_q40, _q41);
								{
								  tree _q41_pops[1];
								  if (gimple_nop_convert (_q41, _q41_pops, valueize))
								    {
								      tree _q60 = _q41_pops[0];
								      switch (TREE_CODE (_q60))
								        {
									case SSA_NAME:
									  if (gimple *_d4 = get_def (valueize, _q60))
									    {
									      if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									        switch (gimple_assign_rhs_code (_a4))
										  {
										  case PLUS_EXPR:
										    {
										      tree _q70 = gimple_assign_rhs1 (_a4);
										      _q70 = do_valueize (valueize, _q70);
										      tree _q71 = gimple_assign_rhs2 (_a4);
										      _q71 = do_valueize (valueize, _q71);
										      if (tree_swap_operands_p (_q70, _q71))
										        std::swap (_q70, _q71);
										      {
											tree _q70_pops[1];
											if (gimple_nop_convert (_q70, _q70_pops, valueize))
											  {
											    tree _q80 = _q70_pops[0];
											    if ((_q80 == _q40 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q40, 0) && types_match (_q80, _q40)))
											      {
												{
												  tree _q71_pops[1];
												  if (gimple_nop_convert (_q71, _q71_pops, valueize))
												    {
												      tree _q100 = _q71_pops[0];
												      if (integer_zerop (_q31))
													{
													  switch (TREE_CODE (_q21))
													    {
													    case SSA_NAME:
													      if (gimple *_d5 = get_def (valueize, _q21))
													        {
														  if (gassign *_a5 = dyn_cast <gassign *> (_d5))
														    switch (gimple_assign_rhs_code (_a5))
														      {
														      case GE_EXPR:
														        {
															  tree _q130 = gimple_assign_rhs1 (_a5);
															  _q130 = do_valueize (valueize, _q130);
															  tree _q131 = gimple_assign_rhs2 (_a5);
															  _q131 = do_valueize (valueize, _q131);
															  switch (TREE_CODE (_q130))
															    {
															    case SSA_NAME:
															      if (gimple *_d6 = get_def (valueize, _q130))
															        {
																  if (gassign *_a6 = dyn_cast <gassign *> (_d6))
																    switch (gimple_assign_rhs_code (_a6))
																      {
																      case BIT_XOR_EXPR:
																        {
																	  tree _q140 = gimple_assign_rhs1 (_a6);
																	  _q140 = do_valueize (valueize, _q140);
																	  tree _q141 = gimple_assign_rhs2 (_a6);
																	  _q141 = do_valueize (valueize, _q141);
																	  if (tree_swap_operands_p (_q140, _q141))
																	    std::swap (_q140, _q141);
																	  if ((_q140 == _q40 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q40, 0) && types_match (_q140, _q40)))
																	    {
																	      if ((_q141 == _q100 && ! TREE_SIDE_EFFECTS (_q141)) || (operand_equal_p (_q141, _q100, 0) && types_match (_q141, _q100)))
																		{
																		  if (integer_zerop (_q131))
																		    {
																		      {
																			tree _p1_pops[1];
																			if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																			  {
																			    tree _q180 = _p1_pops[0];
																			    if ((_q180 == _q40 && ! TREE_SIDE_EFFECTS (_q180)) || (operand_equal_p (_q180, _q40, 0) && types_match (_q180, _q40)))
																			      {
																				if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																				  {
																				    {
																				      tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																				      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																					{
																					  {
																					    res_ops[0] = captures[0];
																					    res_ops[1] = captures[1];
																					    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 74, __FILE__, __LINE__, false);
																					    return true;
																					  }
																					}
																				    }
																				  }
																			      }
																			  }
																		      }
																		    }
																	        }
																	    }
																	  if ((_q140 == _q100 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q100, 0) && types_match (_q140, _q100)))
																	    {
																	      if ((_q141 == _q40 && ! TREE_SIDE_EFFECTS (_q141)) || (operand_equal_p (_q141, _q40, 0) && types_match (_q141, _q40)))
																		{
																		  if (integer_zerop (_q131))
																		    {
																		      {
																			tree _p1_pops[1];
																			if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																			  {
																			    tree _q180 = _p1_pops[0];
																			    if ((_q180 == _q40 && ! TREE_SIDE_EFFECTS (_q180)) || (operand_equal_p (_q180, _q40, 0) && types_match (_q180, _q40)))
																			      {
																				if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																				  {
																				    {
																				      tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																				      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																					{
																					  {
																					    res_ops[0] = captures[0];
																					    res_ops[1] = captures[1];
																					    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 74, __FILE__, __LINE__, false);
																					    return true;
																					  }
																					}
																				    }
																				  }
																			      }
																			  }
																		      }
																		    }
																	        }
																	    }
																          break;
																        }
																      default:;
																      }
															        }
															      break;
															    default:;
															    }
														          break;
														        }
														      case BIT_NOT_EXPR:
														        {
															  tree _q130 = gimple_assign_rhs1 (_a5);
															  _q130 = do_valueize (valueize, _q130);
															  switch (TREE_CODE (_q130))
															    {
															    case SSA_NAME:
															      if (gimple *_d6 = get_def (valueize, _q130))
															        {
																  if (gassign *_a6 = dyn_cast <gassign *> (_d6))
																    switch (gimple_assign_rhs_code (_a6))
																      {
																      case LT_EXPR:
																        {
																	  tree _q140 = gimple_assign_rhs1 (_a6);
																	  _q140 = do_valueize (valueize, _q140);
																	  tree _q141 = gimple_assign_rhs2 (_a6);
																	  _q141 = do_valueize (valueize, _q141);
																	  switch (TREE_CODE (_q140))
																	    {
																	    case SSA_NAME:
																	      if (gimple *_d7 = get_def (valueize, _q140))
																	        {
																		  if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																		    switch (gimple_assign_rhs_code (_a7))
																		      {
																		      case BIT_XOR_EXPR:
																		        {
																			  tree _q150 = gimple_assign_rhs1 (_a7);
																			  _q150 = do_valueize (valueize, _q150);
																			  tree _q151 = gimple_assign_rhs2 (_a7);
																			  _q151 = do_valueize (valueize, _q151);
																			  if (tree_swap_operands_p (_q150, _q151))
																			    std::swap (_q150, _q151);
																			  if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																			    {
																			      if ((_q151 == _q100 && ! TREE_SIDE_EFFECTS (_q151)) || (operand_equal_p (_q151, _q100, 0) && types_match (_q151, _q100)))
																				{
																				  if (integer_zerop (_q141))
																				    {
																				      {
																					tree _p1_pops[1];
																					if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																					  {
																					    tree _q190 = _p1_pops[0];
																					    if ((_q190 == _q40 && ! TREE_SIDE_EFFECTS (_q190)) || (operand_equal_p (_q190, _q40, 0) && types_match (_q190, _q40)))
																					      {
																						if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																						  {
																						    {
																						      tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																						      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																							{
																							  {
																							    res_ops[0] = captures[0];
																							    res_ops[1] = captures[1];
																							    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 75, __FILE__, __LINE__, false);
																							    return true;
																							  }
																							}
																						    }
																						  }
																					      }
																					  }
																				      }
																				    }
																			        }
																			    }
																			  if ((_q150 == _q100 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q100, 0) && types_match (_q150, _q100)))
																			    {
																			      if ((_q151 == _q40 && ! TREE_SIDE_EFFECTS (_q151)) || (operand_equal_p (_q151, _q40, 0) && types_match (_q151, _q40)))
																				{
																				  if (integer_zerop (_q141))
																				    {
																				      {
																					tree _p1_pops[1];
																					if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																					  {
																					    tree _q190 = _p1_pops[0];
																					    if ((_q190 == _q40 && ! TREE_SIDE_EFFECTS (_q190)) || (operand_equal_p (_q190, _q40, 0) && types_match (_q190, _q40)))
																					      {
																						if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																						  {
																						    {
																						      tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																						      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																							{
																							  {
																							    res_ops[0] = captures[0];
																							    res_ops[1] = captures[1];
																							    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 75, __FILE__, __LINE__, false);
																							    return true;
																							  }
																							}
																						    }
																						  }
																					      }
																					  }
																				      }
																				    }
																			        }
																			    }
																		          break;
																		        }
																		      default:;
																		      }
																	        }
																	      break;
																	    default:;
																	    }
																          break;
																        }
																      default:;
																      }
															        }
															      break;
															    default:;
															    }
														          break;
														        }
														      default:;
														      }
													        }
													      break;
													    default:;
													    }
												        }
												    }
												}
											      }
											  }
										      }
										      break;
										    }
										  default:;
										  }
									    }
									  break;
								        default:;
								        }
								    }
								}
							        break;
							      }
							    default:;
							    }
						      }
						    break;
					          default:;
					          }
					        break;
					      }
					    case GE_EXPR:
					      {
						tree _q30 = gimple_assign_rhs1 (_a2);
						_q30 = do_valueize (valueize, _q30);
						tree _q31 = gimple_assign_rhs2 (_a2);
						_q31 = do_valueize (valueize, _q31);
						switch (TREE_CODE (_q30))
						  {
						  case SSA_NAME:
						    if (gimple *_d3 = get_def (valueize, _q30))
						      {
							if (gassign *_a3 = dyn_cast <gassign *> (_d3))
							  switch (gimple_assign_rhs_code (_a3))
							    {
							    case BIT_XOR_EXPR:
							      {
								tree _q40 = gimple_assign_rhs1 (_a3);
								_q40 = do_valueize (valueize, _q40);
								tree _q41 = gimple_assign_rhs2 (_a3);
								_q41 = do_valueize (valueize, _q41);
								if (tree_swap_operands_p (_q40, _q41))
								  std::swap (_q40, _q41);
								if (integer_zerop (_q31))
								  {
								    switch (TREE_CODE (_q21))
								      {
								      case SSA_NAME:
								        if (gimple *_d4 = get_def (valueize, _q21))
								          {
									    if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									      switch (gimple_assign_rhs_code (_a4))
										{
										case LT_EXPR:
										  {
										    tree _q80 = gimple_assign_rhs1 (_a4);
										    _q80 = do_valueize (valueize, _q80);
										    tree _q81 = gimple_assign_rhs2 (_a4);
										    _q81 = do_valueize (valueize, _q81);
										    switch (TREE_CODE (_q80))
										      {
										      case SSA_NAME:
										        if (gimple *_d5 = get_def (valueize, _q80))
										          {
											    if (gassign *_a5 = dyn_cast <gassign *> (_d5))
											      switch (gimple_assign_rhs_code (_a5))
												{
												case BIT_XOR_EXPR:
												  {
												    tree _q90 = gimple_assign_rhs1 (_a5);
												    _q90 = do_valueize (valueize, _q90);
												    tree _q91 = gimple_assign_rhs2 (_a5);
												    _q91 = do_valueize (valueize, _q91);
												    if (tree_swap_operands_p (_q90, _q91))
												      std::swap (_q90, _q91);
												    if ((_q90 == _q40 && ! TREE_SIDE_EFFECTS (_q90)) || (operand_equal_p (_q90, _q40, 0) && types_match (_q90, _q40)))
												      {
													{
													  tree _q91_pops[1];
													  if (gimple_nop_convert (_q91, _q91_pops, valueize))
													    {
													      tree _q110 = _q91_pops[0];
													      switch (TREE_CODE (_q110))
													        {
														case SSA_NAME:
														  if (gimple *_d6 = get_def (valueize, _q110))
														    {
														      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
														        switch (gimple_assign_rhs_code (_a6))
															  {
															  case PLUS_EXPR:
															    {
															      tree _q120 = gimple_assign_rhs1 (_a6);
															      _q120 = do_valueize (valueize, _q120);
															      tree _q121 = gimple_assign_rhs2 (_a6);
															      _q121 = do_valueize (valueize, _q121);
															      if (tree_swap_operands_p (_q120, _q121))
															        std::swap (_q120, _q121);
															      {
																tree _q120_pops[1];
																if (gimple_nop_convert (_q120, _q120_pops, valueize))
																  {
																    tree _q130 = _q120_pops[0];
																    if ((_q130 == _q40 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q40, 0) && types_match (_q130, _q40)))
																      {
																	{
																	  tree _q121_pops[1];
																	  if (gimple_nop_convert (_q121, _q121_pops, valueize))
																	    {
																	      tree _q150 = _q121_pops[0];
																	      if ((_q150 == _q41 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q41, 0) && types_match (_q150, _q41)))
																		{
																		  if (integer_zerop (_q81))
																		    {
																		      {
																			tree _p1_pops[1];
																			if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																			  {
																			    tree _q180 = _p1_pops[0];
																			    if ((_q180 == _q40 && ! TREE_SIDE_EFFECTS (_q180)) || (operand_equal_p (_q180, _q40, 0) && types_match (_q180, _q40)))
																			      {
																				if ((_p2 == _q91 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q91, 0) && types_match (_p2, _q91)))
																				  {
																				    {
																				      tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q41, _q91 };
																				      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																					{
																					  {
																					    res_ops[0] = captures[0];
																					    res_ops[1] = captures[1];
																					    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 74, __FILE__, __LINE__, false);
																					    return true;
																					  }
																					}
																				    }
																				  }
																			      }
																			  }
																		      }
																		    }
																	        }
																	    }
																	}
																      }
																  }
															      }
															      break;
															    }
															  default:;
															  }
														    }
														  break;
													        default:;
													        }
													    }
													}
												      }
												    if ((_q90 == _q41 && ! TREE_SIDE_EFFECTS (_q90)) || (operand_equal_p (_q90, _q41, 0) && types_match (_q90, _q41)))
												      {
													{
													  tree _q91_pops[1];
													  if (gimple_nop_convert (_q91, _q91_pops, valueize))
													    {
													      tree _q110 = _q91_pops[0];
													      switch (TREE_CODE (_q110))
													        {
														case SSA_NAME:
														  if (gimple *_d6 = get_def (valueize, _q110))
														    {
														      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
														        switch (gimple_assign_rhs_code (_a6))
															  {
															  case PLUS_EXPR:
															    {
															      tree _q120 = gimple_assign_rhs1 (_a6);
															      _q120 = do_valueize (valueize, _q120);
															      tree _q121 = gimple_assign_rhs2 (_a6);
															      _q121 = do_valueize (valueize, _q121);
															      if (tree_swap_operands_p (_q120, _q121))
															        std::swap (_q120, _q121);
															      {
																tree _q120_pops[1];
																if (gimple_nop_convert (_q120, _q120_pops, valueize))
																  {
																    tree _q130 = _q120_pops[0];
																    if ((_q130 == _q41 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q41, 0) && types_match (_q130, _q41)))
																      {
																	{
																	  tree _q121_pops[1];
																	  if (gimple_nop_convert (_q121, _q121_pops, valueize))
																	    {
																	      tree _q150 = _q121_pops[0];
																	      if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																		{
																		  if (integer_zerop (_q81))
																		    {
																		      {
																			tree _p1_pops[1];
																			if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																			  {
																			    tree _q180 = _p1_pops[0];
																			    if ((_q180 == _q41 && ! TREE_SIDE_EFFECTS (_q180)) || (operand_equal_p (_q180, _q41, 0) && types_match (_q180, _q41)))
																			      {
																				if ((_p2 == _q91 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q91, 0) && types_match (_p2, _q91)))
																				  {
																				    {
																				      tree captures[3] ATTRIBUTE_UNUSED = { _q41, _q40, _q91 };
																				      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																					{
																					  {
																					    res_ops[0] = captures[0];
																					    res_ops[1] = captures[1];
																					    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 74, __FILE__, __LINE__, false);
																					    return true;
																					  }
																					}
																				    }
																				  }
																			      }
																			  }
																		      }
																		    }
																	        }
																	    }
																	}
																      }
																  }
															      }
															      break;
															    }
															  default:;
															  }
														    }
														  break;
													        default:;
													        }
													    }
													}
												      }
												    break;
												  }
												default:;
												}
										          }
										        break;
										      default:;
										      }
										    break;
										  }
										default:;
										}
								          }
								        break;
								      default:;
								      }
								  }
							        break;
							      }
							    default:;
							    }
						      }
						    break;
					          default:;
					          }
					        break;
					      }
					    case BIT_NOT_EXPR:
					      {
						tree _q30 = gimple_assign_rhs1 (_a2);
						_q30 = do_valueize (valueize, _q30);
						switch (TREE_CODE (_q30))
						  {
						  case SSA_NAME:
						    if (gimple *_d3 = get_def (valueize, _q30))
						      {
							if (gassign *_a3 = dyn_cast <gassign *> (_d3))
							  switch (gimple_assign_rhs_code (_a3))
							    {
							    case LT_EXPR:
							      {
								tree _q40 = gimple_assign_rhs1 (_a3);
								_q40 = do_valueize (valueize, _q40);
								tree _q41 = gimple_assign_rhs2 (_a3);
								_q41 = do_valueize (valueize, _q41);
								switch (TREE_CODE (_q40))
								  {
								  case SSA_NAME:
								    if (gimple *_d4 = get_def (valueize, _q40))
								      {
									if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									  switch (gimple_assign_rhs_code (_a4))
									    {
									    case BIT_XOR_EXPR:
									      {
										tree _q50 = gimple_assign_rhs1 (_a4);
										_q50 = do_valueize (valueize, _q50);
										tree _q51 = gimple_assign_rhs2 (_a4);
										_q51 = do_valueize (valueize, _q51);
										if (tree_swap_operands_p (_q50, _q51))
										  std::swap (_q50, _q51);
										if (integer_zerop (_q41))
										  {
										    switch (TREE_CODE (_q21))
										      {
										      case SSA_NAME:
										        if (gimple *_d5 = get_def (valueize, _q21))
										          {
											    if (gassign *_a5 = dyn_cast <gassign *> (_d5))
											      switch (gimple_assign_rhs_code (_a5))
												{
												case LT_EXPR:
												  {
												    tree _q90 = gimple_assign_rhs1 (_a5);
												    _q90 = do_valueize (valueize, _q90);
												    tree _q91 = gimple_assign_rhs2 (_a5);
												    _q91 = do_valueize (valueize, _q91);
												    switch (TREE_CODE (_q90))
												      {
												      case SSA_NAME:
												        if (gimple *_d6 = get_def (valueize, _q90))
												          {
													    if (gassign *_a6 = dyn_cast <gassign *> (_d6))
													      switch (gimple_assign_rhs_code (_a6))
														{
														case BIT_XOR_EXPR:
														  {
														    tree _q100 = gimple_assign_rhs1 (_a6);
														    _q100 = do_valueize (valueize, _q100);
														    tree _q101 = gimple_assign_rhs2 (_a6);
														    _q101 = do_valueize (valueize, _q101);
														    if (tree_swap_operands_p (_q100, _q101))
														      std::swap (_q100, _q101);
														    if ((_q100 == _q50 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q50, 0) && types_match (_q100, _q50)))
														      {
															{
															  tree _q101_pops[1];
															  if (gimple_nop_convert (_q101, _q101_pops, valueize))
															    {
															      tree _q120 = _q101_pops[0];
															      switch (TREE_CODE (_q120))
															        {
																case SSA_NAME:
																  if (gimple *_d7 = get_def (valueize, _q120))
																    {
																      if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																        switch (gimple_assign_rhs_code (_a7))
																	  {
																	  case PLUS_EXPR:
																	    {
																	      tree _q130 = gimple_assign_rhs1 (_a7);
																	      _q130 = do_valueize (valueize, _q130);
																	      tree _q131 = gimple_assign_rhs2 (_a7);
																	      _q131 = do_valueize (valueize, _q131);
																	      if (tree_swap_operands_p (_q130, _q131))
																	        std::swap (_q130, _q131);
																	      {
																		tree _q130_pops[1];
																		if (gimple_nop_convert (_q130, _q130_pops, valueize))
																		  {
																		    tree _q140 = _q130_pops[0];
																		    if ((_q140 == _q50 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q50, 0) && types_match (_q140, _q50)))
																		      {
																			{
																			  tree _q131_pops[1];
																			  if (gimple_nop_convert (_q131, _q131_pops, valueize))
																			    {
																			      tree _q160 = _q131_pops[0];
																			      if ((_q160 == _q51 && ! TREE_SIDE_EFFECTS (_q160)) || (operand_equal_p (_q160, _q51, 0) && types_match (_q160, _q51)))
																				{
																				  if (integer_zerop (_q91))
																				    {
																				      {
																					tree _p1_pops[1];
																					if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																					  {
																					    tree _q190 = _p1_pops[0];
																					    if ((_q190 == _q50 && ! TREE_SIDE_EFFECTS (_q190)) || (operand_equal_p (_q190, _q50, 0) && types_match (_q190, _q50)))
																					      {
																						if ((_p2 == _q101 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q101, 0) && types_match (_p2, _q101)))
																						  {
																						    {
																						      tree captures[3] ATTRIBUTE_UNUSED = { _q50, _q51, _q101 };
																						      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																							{
																							  {
																							    res_ops[0] = captures[0];
																							    res_ops[1] = captures[1];
																							    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 75, __FILE__, __LINE__, false);
																							    return true;
																							  }
																							}
																						    }
																						  }
																					      }
																					  }
																				      }
																				    }
																			        }
																			    }
																			}
																		      }
																		  }
																	      }
																	      break;
																	    }
																	  default:;
																	  }
																    }
																  break;
															        default:;
															        }
															    }
															}
														      }
														    if ((_q100 == _q51 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q51, 0) && types_match (_q100, _q51)))
														      {
															{
															  tree _q101_pops[1];
															  if (gimple_nop_convert (_q101, _q101_pops, valueize))
															    {
															      tree _q120 = _q101_pops[0];
															      switch (TREE_CODE (_q120))
															        {
																case SSA_NAME:
																  if (gimple *_d7 = get_def (valueize, _q120))
																    {
																      if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																        switch (gimple_assign_rhs_code (_a7))
																	  {
																	  case PLUS_EXPR:
																	    {
																	      tree _q130 = gimple_assign_rhs1 (_a7);
																	      _q130 = do_valueize (valueize, _q130);
																	      tree _q131 = gimple_assign_rhs2 (_a7);
																	      _q131 = do_valueize (valueize, _q131);
																	      if (tree_swap_operands_p (_q130, _q131))
																	        std::swap (_q130, _q131);
																	      {
																		tree _q130_pops[1];
																		if (gimple_nop_convert (_q130, _q130_pops, valueize))
																		  {
																		    tree _q140 = _q130_pops[0];
																		    if ((_q140 == _q51 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q51, 0) && types_match (_q140, _q51)))
																		      {
																			{
																			  tree _q131_pops[1];
																			  if (gimple_nop_convert (_q131, _q131_pops, valueize))
																			    {
																			      tree _q160 = _q131_pops[0];
																			      if ((_q160 == _q50 && ! TREE_SIDE_EFFECTS (_q160)) || (operand_equal_p (_q160, _q50, 0) && types_match (_q160, _q50)))
																				{
																				  if (integer_zerop (_q91))
																				    {
																				      {
																					tree _p1_pops[1];
																					if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																					  {
																					    tree _q190 = _p1_pops[0];
																					    if ((_q190 == _q51 && ! TREE_SIDE_EFFECTS (_q190)) || (operand_equal_p (_q190, _q51, 0) && types_match (_q190, _q51)))
																					      {
																						if ((_p2 == _q101 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q101, 0) && types_match (_p2, _q101)))
																						  {
																						    {
																						      tree captures[3] ATTRIBUTE_UNUSED = { _q51, _q50, _q101 };
																						      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																							{
																							  {
																							    res_ops[0] = captures[0];
																							    res_ops[1] = captures[1];
																							    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 75, __FILE__, __LINE__, false);
																							    return true;
																							  }
																							}
																						    }
																						  }
																					      }
																					  }
																				      }
																				    }
																			        }
																			    }
																			}
																		      }
																		  }
																	      }
																	      break;
																	    }
																	  default:;
																	  }
																    }
																  break;
															        default:;
															        }
															    }
															}
														      }
														    break;
														  }
														default:;
														}
												          }
												        break;
												      default:;
												      }
												    break;
												  }
												default:;
												}
										          }
										        break;
										      default:;
										      }
										  }
									        break;
									      }
									    default:;
									    }
								      }
								    break;
							          default:;
							          }
							        break;
							      }
							    default:;
							    }
						      }
						    break;
					          default:;
					          }
					        break;
					      }
					    default:;
					    }
				      }
				    break;
			          default:;
			          }
			      }
			  }
		        break;
		      }
		    case NE_EXPR:
		      {
			tree _q20 = TREE_OPERAND (_p0, 0);
			if ((TREE_CODE (_q20) == SSA_NAME
			     || is_gimple_min_invariant (_q20)))
			  {
			    _q20 = do_valueize (valueize, _q20);
			    tree _q21 = TREE_OPERAND (_p0, 1);
			    if ((TREE_CODE (_q21) == SSA_NAME
			         || is_gimple_min_invariant (_q21)))
			      {
				_q21 = do_valueize (valueize, _q21);
				if (tree_swap_operands_p (_q20, _q21))
				  std::swap (_q20, _q21);
				switch (TREE_CODE (_q20))
				  {
				  case SSA_NAME:
				    if (gimple *_d2 = get_def (valueize, _q20))
				      {
					if (gassign *_a2 = dyn_cast <gassign *> (_d2))
					  switch (gimple_assign_rhs_code (_a2))
					    {
					    case IMAGPART_EXPR:
					      {
						tree _q30 = TREE_OPERAND (gimple_assign_rhs1 (_a2), 0);
						if ((TREE_CODE (_q30) == SSA_NAME
						     || is_gimple_min_invariant (_q30)))
						  {
						    _q30 = do_valueize (valueize, _q30);
						    switch (TREE_CODE (_q30))
						      {
						      case SSA_NAME:
						        if (gimple *_d3 = get_def (valueize, _q30))
						          {
							    if (gcall *_c3 = dyn_cast <gcall *> (_d3))
							      switch (gimple_call_combined_fn (_c3))
								{
								case CFN_ADD_OVERFLOW:
								  if (gimple_call_num_args (_c3) == 2)
								    {
								      tree _q40 = gimple_call_arg (_c3, 0);
								      _q40 = do_valueize (valueize, _q40);
								      tree _q41 = gimple_call_arg (_c3, 1);
								      _q41 = do_valueize (valueize, _q41);
								      if (tree_swap_operands_p (_q40, _q41))
								        std::swap (_q40, _q41);
								      if (integer_zerop (_q21))
									{
									  {
									    tree _p1_pops[1];
									    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
									      {
										tree _q80 = _p1_pops[0];
										if ((_q80 == _q40 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q40, 0) && types_match (_q80, _q40)))
										  {
										    switch (TREE_CODE (_p2))
										      {
										      case SSA_NAME:
										        if (gimple *_d4 = get_def (valueize, _p2))
										          {
											    if (gassign *_a4 = dyn_cast <gassign *> (_d4))
											      switch (gimple_assign_rhs_code (_a4))
												{
												case REALPART_EXPR:
												  {
												    tree _q100 = TREE_OPERAND (gimple_assign_rhs1 (_a4), 0);
												    if ((TREE_CODE (_q100) == SSA_NAME
												         || is_gimple_min_invariant (_q100)))
												      {
													_q100 = do_valueize (valueize, _q100);
													if ((_q100 == _q30 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q30, 0) && types_match (_q100, _q30)))
													  {
													    {
													      tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q41, _q30 };
													      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
														{
														  {
														    res_ops[0] = captures[0];
														    res_ops[1] = captures[1];
														    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 76, __FILE__, __LINE__, false);
														    return true;
														  }
														}
													    }
													  }
												      }
												    break;
												  }
												default:;
												}
										          }
										        break;
										      default:;
										      }
										  }
										if ((_q80 == _q41 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q41, 0) && types_match (_q80, _q41)))
										  {
										    switch (TREE_CODE (_p2))
										      {
										      case SSA_NAME:
										        if (gimple *_d4 = get_def (valueize, _p2))
										          {
											    if (gassign *_a4 = dyn_cast <gassign *> (_d4))
											      switch (gimple_assign_rhs_code (_a4))
												{
												case REALPART_EXPR:
												  {
												    tree _q100 = TREE_OPERAND (gimple_assign_rhs1 (_a4), 0);
												    if ((TREE_CODE (_q100) == SSA_NAME
												         || is_gimple_min_invariant (_q100)))
												      {
													_q100 = do_valueize (valueize, _q100);
													if ((_q100 == _q30 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q30, 0) && types_match (_q100, _q30)))
													  {
													    {
													      tree captures[3] ATTRIBUTE_UNUSED = { _q41, _q40, _q30 };
													      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
														{
														  {
														    res_ops[0] = captures[0];
														    res_ops[1] = captures[1];
														    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 76, __FILE__, __LINE__, false);
														    return true;
														  }
														}
													    }
													  }
												      }
												    break;
												  }
												default:;
												}
										          }
										        break;
										      default:;
										      }
										  }
									      }
									  }
								        }
								    }
								  break;
								default:;
								}
						          }
						        break;
						      default:;
						      }
						  }
					        break;
					      }
					    default:;
					    }
				      }
				    break;
			          default:;
			          }
			      }
			  }
		        break;
		      }
		    default:;
		    }
	          break;
	        }
	      default:;
	      }
	  else if (gphi *_a1 = dyn_cast <gphi *> (_d1))
	    {
	      basic_block _b1 = gimple_bb (_a1);
	      tree _p1, _p2;
	      gcond *_cond_1 = match_cond_with_binary_phi (_a1, &_p1, &_p2);
	      if (_cond_1)
		{
		  tree _cond_lhs_1 = gimple_cond_lhs (_cond_1);
		  tree _cond_rhs_1 = gimple_cond_rhs (_cond_1);
		  tree _p0 = build2 (gimple_cond_code (_cond_1), boolean_type_node, _cond_lhs_1, _cond_rhs_1);
		  switch (TREE_CODE (_p0))
		    {
		    case SSA_NAME:
		      if (gimple *_d2 = get_def (valueize, _p0))
		        {
			  if (gassign *_a2 = dyn_cast <gassign *> (_d2))
			    switch (gimple_assign_rhs_code (_a2))
			      {
			      case LT_EXPR:
			        {
				  tree _q20 = gimple_assign_rhs1 (_a2);
				  _q20 = do_valueize (valueize, _q20);
				  tree _q21 = gimple_assign_rhs2 (_a2);
				  _q21 = do_valueize (valueize, _q21);
				  switch (TREE_CODE (_q20))
				    {
				    case SSA_NAME:
				      if (gimple *_d3 = get_def (valueize, _q20))
				        {
					  if (gassign *_a3 = dyn_cast <gassign *> (_d3))
					    switch (gimple_assign_rhs_code (_a3))
					      {
					      case BIT_AND_EXPR:
					        {
						  tree _q30 = gimple_assign_rhs1 (_a3);
						  _q30 = do_valueize (valueize, _q30);
						  tree _q31 = gimple_assign_rhs2 (_a3);
						  _q31 = do_valueize (valueize, _q31);
						  if (tree_swap_operands_p (_q30, _q31))
						    std::swap (_q30, _q31);
						  switch (TREE_CODE (_q30))
						    {
						    case SSA_NAME:
						      if (gimple *_d4 = get_def (valueize, _q30))
						        {
							  if (gassign *_a4 = dyn_cast <gassign *> (_d4))
							    switch (gimple_assign_rhs_code (_a4))
							      {
							      case BIT_XOR_EXPR:
							        {
								  tree _q40 = gimple_assign_rhs1 (_a4);
								  _q40 = do_valueize (valueize, _q40);
								  tree _q41 = gimple_assign_rhs2 (_a4);
								  _q41 = do_valueize (valueize, _q41);
								  if (tree_swap_operands_p (_q40, _q41))
								    std::swap (_q40, _q41);
								  {
								    tree _q41_pops[1];
								    if (gimple_nop_convert (_q41, _q41_pops, valueize))
								      {
									tree _q60 = _q41_pops[0];
									switch (TREE_CODE (_q60))
									  {
									  case SSA_NAME:
									    if (gimple *_d5 = get_def (valueize, _q60))
									      {
										if (gassign *_a5 = dyn_cast <gassign *> (_d5))
										  switch (gimple_assign_rhs_code (_a5))
										    {
										    case PLUS_EXPR:
										      {
											tree _q70 = gimple_assign_rhs1 (_a5);
											_q70 = do_valueize (valueize, _q70);
											tree _q71 = gimple_assign_rhs2 (_a5);
											_q71 = do_valueize (valueize, _q71);
											if (tree_swap_operands_p (_q70, _q71))
											  std::swap (_q70, _q71);
											{
											  tree _q70_pops[1];
											  if (gimple_nop_convert (_q70, _q70_pops, valueize))
											    {
											      tree _q80 = _q70_pops[0];
											      if ((_q80 == _q40 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q40, 0) && types_match (_q80, _q40)))
												{
												  {
												    tree _q71_pops[1];
												    if (gimple_nop_convert (_q71, _q71_pops, valueize))
												      {
													tree _q100 = _q71_pops[0];
													switch (TREE_CODE (_q31))
													  {
													  case SSA_NAME:
													    if (gimple *_d6 = get_def (valueize, _q31))
													      {
														if (gassign *_a6 = dyn_cast <gassign *> (_d6))
														  switch (gimple_assign_rhs_code (_a6))
														    {
														    case BIT_NOT_EXPR:
														      {
															tree _q120 = gimple_assign_rhs1 (_a6);
															_q120 = do_valueize (valueize, _q120);
															switch (TREE_CODE (_q120))
															  {
															  case SSA_NAME:
															    if (gimple *_d7 = get_def (valueize, _q120))
															      {
																if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																  switch (gimple_assign_rhs_code (_a7))
																    {
																    case BIT_XOR_EXPR:
																      {
																	tree _q130 = gimple_assign_rhs1 (_a7);
																	_q130 = do_valueize (valueize, _q130);
																	tree _q131 = gimple_assign_rhs2 (_a7);
																	_q131 = do_valueize (valueize, _q131);
																	if (tree_swap_operands_p (_q130, _q131))
																	  std::swap (_q130, _q131);
																	if ((_q130 == _q40 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q40, 0) && types_match (_q130, _q40)))
																	  {
																	    if ((_q131 == _q100 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q100, 0) && types_match (_q131, _q100)))
																	      {
																		if (integer_zerop (_q21))
																		  {
																		    {
																		      tree _p1_pops[1];
																		      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		        {
																			  tree _q170 = _p1_pops[0];
																			  if ((_q170 == _q40 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q40, 0) && types_match (_q170, _q40)))
																			    {
																			      if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																				{
																				  {
																				    tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																				    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				      {
																					{
																					  res_ops[0] = captures[0];
																					  res_ops[1] = captures[1];
																					  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					  return true;
																					}
																				      }
																				  }
																			        }
																			    }
																		        }
																		    }
																		  }
																	      }
																	  }
																	if ((_q130 == _q100 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q100, 0) && types_match (_q130, _q100)))
																	  {
																	    if ((_q131 == _q40 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q40, 0) && types_match (_q131, _q40)))
																	      {
																		if (integer_zerop (_q21))
																		  {
																		    {
																		      tree _p1_pops[1];
																		      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		        {
																			  tree _q170 = _p1_pops[0];
																			  if ((_q170 == _q40 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q40, 0) && types_match (_q170, _q40)))
																			    {
																			      if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																				{
																				  {
																				    tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																				    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				      {
																					{
																					  res_ops[0] = captures[0];
																					  res_ops[1] = captures[1];
																					  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					  return true;
																					}
																				      }
																				  }
																			        }
																			    }
																		        }
																		    }
																		  }
																	      }
																	  }
																        break;
																      }
																    default:;
																    }
															      }
															    break;
														          default:;
														          }
														        break;
														      }
														    default:;
														    }
													      }
													    break;
												          default:;
												          }
												      }
												  }
											        }
											    }
											}
										        break;
										      }
										    default:;
										    }
									      }
									    break;
								          default:;
								          }
								      }
								  }
								  {
								    tree _q40_pops[1];
								    if (gimple_nop_convert (_q40, _q40_pops, valueize))
								      {
									tree _q50 = _q40_pops[0];
									switch (TREE_CODE (_q50))
									  {
									  case SSA_NAME:
									    if (gimple *_d5 = get_def (valueize, _q50))
									      {
										if (gassign *_a5 = dyn_cast <gassign *> (_d5))
										  switch (gimple_assign_rhs_code (_a5))
										    {
										    case PLUS_EXPR:
										      {
											tree _q60 = gimple_assign_rhs1 (_a5);
											_q60 = do_valueize (valueize, _q60);
											tree _q61 = gimple_assign_rhs2 (_a5);
											_q61 = do_valueize (valueize, _q61);
											if (tree_swap_operands_p (_q60, _q61))
											  std::swap (_q60, _q61);
											{
											  tree _q60_pops[1];
											  if (gimple_nop_convert (_q60, _q60_pops, valueize))
											    {
											      tree _q70 = _q60_pops[0];
											      switch (TREE_CODE (_q61))
											        {
												case INTEGER_CST:
												  {
												    if ((_q41 == _q70 && ! TREE_SIDE_EFFECTS (_q41)) || (operand_equal_p (_q41, _q70, 0) && types_match (_q41, _q70)))
												      {
													switch (TREE_CODE (_q31))
													  {
													  case SSA_NAME:
													    if (gimple *_d6 = get_def (valueize, _q31))
													      {
														if (gassign *_a6 = dyn_cast <gassign *> (_d6))
														  switch (gimple_assign_rhs_code (_a6))
														    {
														    case BIT_XOR_EXPR:
														      {
															tree _q110 = gimple_assign_rhs1 (_a6);
															_q110 = do_valueize (valueize, _q110);
															tree _q111 = gimple_assign_rhs2 (_a6);
															_q111 = do_valueize (valueize, _q111);
															if (tree_swap_operands_p (_q110, _q111))
															  std::swap (_q110, _q111);
															if ((_q110 == _q70 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q70, 0) && types_match (_q110, _q70)))
															  {
															    switch (TREE_CODE (_q111))
															      {
															      case INTEGER_CST:
															        {
																  if (integer_zerop (_q21))
																    {
																      {
																	tree _p1_pops[1];
																	if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																	  {
																	    tree _q150 = _p1_pops[0];
																	    if ((_q150 == _q70 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q70, 0) && types_match (_q150, _q70)))
																	      {
																		if ((_p2 == _q40 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q40, 0) && types_match (_p2, _q40)))
																		  {
																		    {
																		      tree captures[4] ATTRIBUTE_UNUSED = { _q70, _q61, _q40, _q111 };
																		      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																			{
																			  if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			    {
																			      {
																				res_ops[0] = captures[0];
																				res_ops[1] = captures[1];
																				if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																				return true;
																			      }
																			    }
																			}
																		    }
																		  }
																	      }
																	  }
																      }
																    }
															          break;
															        }
															      default:;
															      }
															  }
															switch (TREE_CODE (_q110))
															  {
															  case INTEGER_CST:
															    {
															      if ((_q111 == _q70 && ! TREE_SIDE_EFFECTS (_q111)) || (operand_equal_p (_q111, _q70, 0) && types_match (_q111, _q70)))
																{
																  if (integer_zerop (_q21))
																    {
																      {
																	tree _p1_pops[1];
																	if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																	  {
																	    tree _q150 = _p1_pops[0];
																	    if ((_q150 == _q70 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q70, 0) && types_match (_q150, _q70)))
																	      {
																		if ((_p2 == _q40 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q40, 0) && types_match (_p2, _q40)))
																		  {
																		    {
																		      tree captures[4] ATTRIBUTE_UNUSED = { _q70, _q61, _q40, _q110 };
																		      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																			{
																			  if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			    {
																			      {
																				res_ops[0] = captures[0];
																				res_ops[1] = captures[1];
																				if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																				return true;
																			      }
																			    }
																			}
																		    }
																		  }
																	      }
																	  }
																      }
																    }
															        }
															      break;
															    }
														          default:;
														          }
														        break;
														      }
														    default:;
														    }
													      }
													    break;
												          default:;
												          }
												      }
												    break;
												  }
											        default:;
											        }
											    {
											      tree _q61_pops[1];
											      if (gimple_nop_convert (_q61, _q61_pops, valueize))
											        {
												  tree _q90 = _q61_pops[0];
												  if ((_q41 == _q70 && ! TREE_SIDE_EFFECTS (_q41)) || (operand_equal_p (_q41, _q70, 0) && types_match (_q41, _q70)))
												    {
												      switch (TREE_CODE (_q31))
												        {
													case SSA_NAME:
													  if (gimple *_d6 = get_def (valueize, _q31))
													    {
													      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
													        switch (gimple_assign_rhs_code (_a6))
														  {
														  case BIT_NOT_EXPR:
														    {
														      tree _q120 = gimple_assign_rhs1 (_a6);
														      _q120 = do_valueize (valueize, _q120);
														      switch (TREE_CODE (_q120))
														        {
															case SSA_NAME:
															  if (gimple *_d7 = get_def (valueize, _q120))
															    {
															      if (gassign *_a7 = dyn_cast <gassign *> (_d7))
															        switch (gimple_assign_rhs_code (_a7))
																  {
																  case BIT_XOR_EXPR:
																    {
																      tree _q130 = gimple_assign_rhs1 (_a7);
																      _q130 = do_valueize (valueize, _q130);
																      tree _q131 = gimple_assign_rhs2 (_a7);
																      _q131 = do_valueize (valueize, _q131);
																      if (tree_swap_operands_p (_q130, _q131))
																        std::swap (_q130, _q131);
																      if ((_q130 == _q70 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q70, 0) && types_match (_q130, _q70)))
																	{
																	  if ((_q131 == _q90 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q90, 0) && types_match (_q131, _q90)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  {
																		    tree _p1_pops[1];
																		    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		      {
																			tree _q170 = _p1_pops[0];
																			if ((_q170 == _q70 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q70, 0) && types_match (_q170, _q70)))
																			  {
																			    if ((_p2 == _q40 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q40, 0) && types_match (_p2, _q40)))
																			      {
																				{
																				  tree captures[3] ATTRIBUTE_UNUSED = { _q70, _q90, _q40 };
																				  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				    {
																				      {
																					res_ops[0] = captures[0];
																					res_ops[1] = captures[1];
																					if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					return true;
																				      }
																				    }
																				}
																			      }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																      if ((_q130 == _q90 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q90, 0) && types_match (_q130, _q90)))
																	{
																	  if ((_q131 == _q70 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q70, 0) && types_match (_q131, _q70)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  {
																		    tree _p1_pops[1];
																		    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		      {
																			tree _q170 = _p1_pops[0];
																			if ((_q170 == _q70 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q70, 0) && types_match (_q170, _q70)))
																			  {
																			    if ((_p2 == _q40 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q40, 0) && types_match (_p2, _q40)))
																			      {
																				{
																				  tree captures[3] ATTRIBUTE_UNUSED = { _q70, _q90, _q40 };
																				  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				    {
																				      {
																					res_ops[0] = captures[0];
																					res_ops[1] = captures[1];
																					if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					return true;
																				      }
																				    }
																				}
																			      }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																      break;
																    }
																  default:;
																  }
															    }
															  break;
														        default:;
														        }
														      break;
														    }
														  default:;
														  }
													    }
													  break;
												        default:;
												        }
												    }
											        }
											    }
											    }
											}
										        break;
										      }
										    default:;
										    }
									      }
									    break;
								          default:;
								          }
								      }
								  }
								  switch (TREE_CODE (_q41))
								    {
								    case INTEGER_CST:
								      {
									switch (TREE_CODE (_q31))
									  {
									  case SSA_NAME:
									    if (gimple *_d5 = get_def (valueize, _q31))
									      {
										if (gassign *_a5 = dyn_cast <gassign *> (_d5))
										  switch (gimple_assign_rhs_code (_a5))
										    {
										    case BIT_XOR_EXPR:
										      {
											tree _q70 = gimple_assign_rhs1 (_a5);
											_q70 = do_valueize (valueize, _q70);
											tree _q71 = gimple_assign_rhs2 (_a5);
											_q71 = do_valueize (valueize, _q71);
											if (tree_swap_operands_p (_q70, _q71))
											  std::swap (_q70, _q71);
											if ((_q70 == _q40 && ! TREE_SIDE_EFFECTS (_q70)) || (operand_equal_p (_q70, _q40, 0) && types_match (_q70, _q40)))
											  {
											    {
											      tree _q71_pops[1];
											      if (gimple_nop_convert (_q71, _q71_pops, valueize))
											        {
												  tree _q90 = _q71_pops[0];
												  switch (TREE_CODE (_q90))
												    {
												    case SSA_NAME:
												      if (gimple *_d6 = get_def (valueize, _q90))
												        {
													  if (gassign *_a6 = dyn_cast <gassign *> (_d6))
													    switch (gimple_assign_rhs_code (_a6))
													      {
													      case PLUS_EXPR:
													        {
														  tree _q100 = gimple_assign_rhs1 (_a6);
														  _q100 = do_valueize (valueize, _q100);
														  tree _q101 = gimple_assign_rhs2 (_a6);
														  _q101 = do_valueize (valueize, _q101);
														  if (tree_swap_operands_p (_q100, _q101))
														    std::swap (_q100, _q101);
														  {
														    tree _q100_pops[1];
														    if (gimple_nop_convert (_q100, _q100_pops, valueize))
														      {
															tree _q110 = _q100_pops[0];
															if ((_q110 == _q40 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q40, 0) && types_match (_q110, _q40)))
															  {
															    switch (TREE_CODE (_q101))
															      {
															      case INTEGER_CST:
															        {
																  if (integer_zerop (_q21))
																    {
																      {
																	tree _p1_pops[1];
																	if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																	  {
																	    tree _q150 = _p1_pops[0];
																	    if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																	      {
																		if ((_p2 == _q71 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q71, 0) && types_match (_p2, _q71)))
																		  {
																		    {
																		      tree captures[4] ATTRIBUTE_UNUSED = { _q40, _q101, _q71, _q41 };
																		      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																			{
																			  if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			    {
																			      {
																				res_ops[0] = captures[0];
																				res_ops[1] = captures[1];
																				if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																				return true;
																			      }
																			    }
																			}
																		    }
																		  }
																	      }
																	  }
																      }
																    }
															          break;
															        }
															      default:;
															      }
															  }
														      }
														  }
													          break;
													        }
													      default:;
													      }
												        }
												      break;
												    default:;
												    }
											        }
											    }
											  }
										        break;
										      }
										    default:;
										    }
									      }
									    break;
								          default:;
								          }
								        break;
								      }
								    default:;
								    }
								{
								  tree _q41_pops[1];
								  if (gimple_nop_convert (_q41, _q41_pops, valueize))
								    {
								      tree _q60 = _q41_pops[0];
								      switch (TREE_CODE (_q60))
								        {
									case SSA_NAME:
									  if (gimple *_d5 = get_def (valueize, _q60))
									    {
									      if (gassign *_a5 = dyn_cast <gassign *> (_d5))
									        switch (gimple_assign_rhs_code (_a5))
										  {
										  case PLUS_EXPR:
										    {
										      tree _q70 = gimple_assign_rhs1 (_a5);
										      _q70 = do_valueize (valueize, _q70);
										      tree _q71 = gimple_assign_rhs2 (_a5);
										      _q71 = do_valueize (valueize, _q71);
										      if (tree_swap_operands_p (_q70, _q71))
										        std::swap (_q70, _q71);
										      {
											tree _q70_pops[1];
											if (gimple_nop_convert (_q70, _q70_pops, valueize))
											  {
											    tree _q80 = _q70_pops[0];
											    if ((_q80 == _q40 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q40, 0) && types_match (_q80, _q40)))
											      {
												switch (TREE_CODE (_q71))
												  {
												  case INTEGER_CST:
												    {
												      switch (TREE_CODE (_q31))
												        {
													case SSA_NAME:
													  if (gimple *_d6 = get_def (valueize, _q31))
													    {
													      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
													        switch (gimple_assign_rhs_code (_a6))
														  {
														  case BIT_XOR_EXPR:
														    {
														      tree _q110 = gimple_assign_rhs1 (_a6);
														      _q110 = do_valueize (valueize, _q110);
														      tree _q111 = gimple_assign_rhs2 (_a6);
														      _q111 = do_valueize (valueize, _q111);
														      if (tree_swap_operands_p (_q110, _q111))
														        std::swap (_q110, _q111);
														      if ((_q110 == _q40 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q40, 0) && types_match (_q110, _q40)))
															{
															  switch (TREE_CODE (_q111))
															    {
															    case INTEGER_CST:
															      {
																if (integer_zerop (_q21))
																  {
																    {
																      tree _p1_pops[1];
																      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																        {
																	  tree _q150 = _p1_pops[0];
																	  if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																	    {
																	      if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																		{
																		  {
																		    tree captures[4] ATTRIBUTE_UNUSED = { _q40, _q71, _q41, _q111 };
																		    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																		      {
																			if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			  {
																			    {
																			      res_ops[0] = captures[0];
																			      res_ops[1] = captures[1];
																			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																			      return true;
																			    }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																  }
															        break;
															      }
															    default:;
															    }
														        }
														      switch (TREE_CODE (_q110))
														        {
															case INTEGER_CST:
															  {
															    if ((_q111 == _q40 && ! TREE_SIDE_EFFECTS (_q111)) || (operand_equal_p (_q111, _q40, 0) && types_match (_q111, _q40)))
															      {
																if (integer_zerop (_q21))
																  {
																    {
																      tree _p1_pops[1];
																      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																        {
																	  tree _q150 = _p1_pops[0];
																	  if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																	    {
																	      if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																		{
																		  {
																		    tree captures[4] ATTRIBUTE_UNUSED = { _q40, _q71, _q41, _q110 };
																		    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																		      {
																			if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			  {
																			    {
																			      res_ops[0] = captures[0];
																			      res_ops[1] = captures[1];
																			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																			      return true;
																			    }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																  }
															      }
															    break;
															  }
														        default:;
														        }
														      break;
														    }
														  default:;
														  }
													    }
													  break;
												        default:;
												        }
												      break;
												    }
											          default:;
											          }
											      }
											  }
										      }
										      break;
										    }
										  default:;
										  }
									    }
									  break;
								        default:;
								        }
								    }
								}
								  switch (TREE_CODE (_q40))
								    {
								    case INTEGER_CST:
								      {
									switch (TREE_CODE (_q31))
									  {
									  case SSA_NAME:
									    if (gimple *_d5 = get_def (valueize, _q31))
									      {
										if (gassign *_a5 = dyn_cast <gassign *> (_d5))
										  switch (gimple_assign_rhs_code (_a5))
										    {
										    case BIT_XOR_EXPR:
										      {
											tree _q70 = gimple_assign_rhs1 (_a5);
											_q70 = do_valueize (valueize, _q70);
											tree _q71 = gimple_assign_rhs2 (_a5);
											_q71 = do_valueize (valueize, _q71);
											if (tree_swap_operands_p (_q70, _q71))
											  std::swap (_q70, _q71);
											if ((_q70 == _q41 && ! TREE_SIDE_EFFECTS (_q70)) || (operand_equal_p (_q70, _q41, 0) && types_match (_q70, _q41)))
											  {
											    {
											      tree _q71_pops[1];
											      if (gimple_nop_convert (_q71, _q71_pops, valueize))
											        {
												  tree _q90 = _q71_pops[0];
												  switch (TREE_CODE (_q90))
												    {
												    case SSA_NAME:
												      if (gimple *_d6 = get_def (valueize, _q90))
												        {
													  if (gassign *_a6 = dyn_cast <gassign *> (_d6))
													    switch (gimple_assign_rhs_code (_a6))
													      {
													      case PLUS_EXPR:
													        {
														  tree _q100 = gimple_assign_rhs1 (_a6);
														  _q100 = do_valueize (valueize, _q100);
														  tree _q101 = gimple_assign_rhs2 (_a6);
														  _q101 = do_valueize (valueize, _q101);
														  if (tree_swap_operands_p (_q100, _q101))
														    std::swap (_q100, _q101);
														  {
														    tree _q100_pops[1];
														    if (gimple_nop_convert (_q100, _q100_pops, valueize))
														      {
															tree _q110 = _q100_pops[0];
															if ((_q110 == _q41 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q41, 0) && types_match (_q110, _q41)))
															  {
															    switch (TREE_CODE (_q101))
															      {
															      case INTEGER_CST:
															        {
																  if (integer_zerop (_q21))
																    {
																      {
																	tree _p1_pops[1];
																	if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																	  {
																	    tree _q150 = _p1_pops[0];
																	    if ((_q150 == _q41 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q41, 0) && types_match (_q150, _q41)))
																	      {
																		if ((_p2 == _q71 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q71, 0) && types_match (_p2, _q71)))
																		  {
																		    {
																		      tree captures[4] ATTRIBUTE_UNUSED = { _q41, _q101, _q71, _q40 };
																		      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																			{
																			  if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			    {
																			      {
																				res_ops[0] = captures[0];
																				res_ops[1] = captures[1];
																				if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																				return true;
																			      }
																			    }
																			}
																		    }
																		  }
																	      }
																	  }
																      }
																    }
															          break;
															        }
															      default:;
															      }
															  }
														      }
														  }
													          break;
													        }
													      default:;
													      }
												        }
												      break;
												    default:;
												    }
											        }
											    }
											  }
											{
											  tree _q70_pops[1];
											  if (gimple_nop_convert (_q70, _q70_pops, valueize))
											    {
											      tree _q80 = _q70_pops[0];
											      switch (TREE_CODE (_q80))
											        {
												case SSA_NAME:
												  if (gimple *_d6 = get_def (valueize, _q80))
												    {
												      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
												        switch (gimple_assign_rhs_code (_a6))
													  {
													  case PLUS_EXPR:
													    {
													      tree _q90 = gimple_assign_rhs1 (_a6);
													      _q90 = do_valueize (valueize, _q90);
													      tree _q91 = gimple_assign_rhs2 (_a6);
													      _q91 = do_valueize (valueize, _q91);
													      if (tree_swap_operands_p (_q90, _q91))
													        std::swap (_q90, _q91);
													      {
														tree _q90_pops[1];
														if (gimple_nop_convert (_q90, _q90_pops, valueize))
														  {
														    tree _q100 = _q90_pops[0];
														    if ((_q100 == _q41 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q41, 0) && types_match (_q100, _q41)))
														      {
															switch (TREE_CODE (_q91))
															  {
															  case INTEGER_CST:
															    {
															      if ((_q71 == _q41 && ! TREE_SIDE_EFFECTS (_q71)) || (operand_equal_p (_q71, _q41, 0) && types_match (_q71, _q41)))
																{
																  if (integer_zerop (_q21))
																    {
																      {
																	tree _p1_pops[1];
																	if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																	  {
																	    tree _q150 = _p1_pops[0];
																	    if ((_q150 == _q41 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q41, 0) && types_match (_q150, _q41)))
																	      {
																		if ((_p2 == _q70 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q70, 0) && types_match (_p2, _q70)))
																		  {
																		    {
																		      tree captures[4] ATTRIBUTE_UNUSED = { _q41, _q91, _q70, _q40 };
																		      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																			{
																			  if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			    {
																			      {
																				res_ops[0] = captures[0];
																				res_ops[1] = captures[1];
																				if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																				return true;
																			      }
																			    }
																			}
																		    }
																		  }
																	      }
																	  }
																      }
																    }
															        }
															      break;
															    }
														          default:;
														          }
														      }
														  }
													      }
													      break;
													    }
													  default:;
													  }
												    }
												  break;
											        default:;
											        }
											    }
											}
										        break;
										      }
										    default:;
										    }
									      }
									    break;
								          default:;
								          }
								        break;
								      }
								    default:;
								    }
								  switch (TREE_CODE (_q41))
								    {
								    case INTEGER_CST:
								      {
									switch (TREE_CODE (_q31))
									  {
									  case SSA_NAME:
									    if (gimple *_d5 = get_def (valueize, _q31))
									      {
										if (gassign *_a5 = dyn_cast <gassign *> (_d5))
										  switch (gimple_assign_rhs_code (_a5))
										    {
										    case BIT_XOR_EXPR:
										      {
											tree _q70 = gimple_assign_rhs1 (_a5);
											_q70 = do_valueize (valueize, _q70);
											tree _q71 = gimple_assign_rhs2 (_a5);
											_q71 = do_valueize (valueize, _q71);
											if (tree_swap_operands_p (_q70, _q71))
											  std::swap (_q70, _q71);
											{
											  tree _q70_pops[1];
											  if (gimple_nop_convert (_q70, _q70_pops, valueize))
											    {
											      tree _q80 = _q70_pops[0];
											      switch (TREE_CODE (_q80))
											        {
												case SSA_NAME:
												  if (gimple *_d6 = get_def (valueize, _q80))
												    {
												      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
												        switch (gimple_assign_rhs_code (_a6))
													  {
													  case PLUS_EXPR:
													    {
													      tree _q90 = gimple_assign_rhs1 (_a6);
													      _q90 = do_valueize (valueize, _q90);
													      tree _q91 = gimple_assign_rhs2 (_a6);
													      _q91 = do_valueize (valueize, _q91);
													      if (tree_swap_operands_p (_q90, _q91))
													        std::swap (_q90, _q91);
													      {
														tree _q90_pops[1];
														if (gimple_nop_convert (_q90, _q90_pops, valueize))
														  {
														    tree _q100 = _q90_pops[0];
														    if ((_q100 == _q40 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q40, 0) && types_match (_q100, _q40)))
														      {
															switch (TREE_CODE (_q91))
															  {
															  case INTEGER_CST:
															    {
															      if ((_q71 == _q40 && ! TREE_SIDE_EFFECTS (_q71)) || (operand_equal_p (_q71, _q40, 0) && types_match (_q71, _q40)))
																{
																  if (integer_zerop (_q21))
																    {
																      {
																	tree _p1_pops[1];
																	if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																	  {
																	    tree _q150 = _p1_pops[0];
																	    if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																	      {
																		if ((_p2 == _q70 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q70, 0) && types_match (_p2, _q70)))
																		  {
																		    {
																		      tree captures[4] ATTRIBUTE_UNUSED = { _q40, _q91, _q70, _q41 };
																		      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																			{
																			  if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			    {
																			      {
																				res_ops[0] = captures[0];
																				res_ops[1] = captures[1];
																				if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																				return true;
																			      }
																			    }
																			}
																		    }
																		  }
																	      }
																	  }
																      }
																    }
															        }
															      break;
															    }
														          default:;
														          }
														      }
														  }
													      }
													      break;
													    }
													  default:;
													  }
												    }
												  break;
											        default:;
											        }
											    }
											}
										        break;
										      }
										    default:;
										    }
									      }
									    break;
								          default:;
								          }
								        break;
								      }
								    default:;
								    }
							          break;
							        }
							      case BIT_NOT_EXPR:
							        {
								  tree _q40 = gimple_assign_rhs1 (_a4);
								  _q40 = do_valueize (valueize, _q40);
								  switch (TREE_CODE (_q40))
								    {
								    case SSA_NAME:
								      if (gimple *_d5 = get_def (valueize, _q40))
								        {
									  if (gassign *_a5 = dyn_cast <gassign *> (_d5))
									    switch (gimple_assign_rhs_code (_a5))
									      {
									      case BIT_XOR_EXPR:
									        {
										  tree _q50 = gimple_assign_rhs1 (_a5);
										  _q50 = do_valueize (valueize, _q50);
										  tree _q51 = gimple_assign_rhs2 (_a5);
										  _q51 = do_valueize (valueize, _q51);
										  if (tree_swap_operands_p (_q50, _q51))
										    std::swap (_q50, _q51);
										  switch (TREE_CODE (_q31))
										    {
										    case SSA_NAME:
										      if (gimple *_d6 = get_def (valueize, _q31))
										        {
											  if (gassign *_a6 = dyn_cast <gassign *> (_d6))
											    switch (gimple_assign_rhs_code (_a6))
											      {
											      case BIT_XOR_EXPR:
											        {
												  tree _q80 = gimple_assign_rhs1 (_a6);
												  _q80 = do_valueize (valueize, _q80);
												  tree _q81 = gimple_assign_rhs2 (_a6);
												  _q81 = do_valueize (valueize, _q81);
												  if (tree_swap_operands_p (_q80, _q81))
												    std::swap (_q80, _q81);
												  if ((_q80 == _q50 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q50, 0) && types_match (_q80, _q50)))
												    {
												      {
													tree _q81_pops[1];
													if (gimple_nop_convert (_q81, _q81_pops, valueize))
													  {
													    tree _q100 = _q81_pops[0];
													    switch (TREE_CODE (_q100))
													      {
													      case SSA_NAME:
													        if (gimple *_d7 = get_def (valueize, _q100))
													          {
														    if (gassign *_a7 = dyn_cast <gassign *> (_d7))
														      switch (gimple_assign_rhs_code (_a7))
															{
															case PLUS_EXPR:
															  {
															    tree _q110 = gimple_assign_rhs1 (_a7);
															    _q110 = do_valueize (valueize, _q110);
															    tree _q111 = gimple_assign_rhs2 (_a7);
															    _q111 = do_valueize (valueize, _q111);
															    if (tree_swap_operands_p (_q110, _q111))
															      std::swap (_q110, _q111);
															    {
															      tree _q110_pops[1];
															      if (gimple_nop_convert (_q110, _q110_pops, valueize))
															        {
																  tree _q120 = _q110_pops[0];
																  if ((_q120 == _q50 && ! TREE_SIDE_EFFECTS (_q120)) || (operand_equal_p (_q120, _q50, 0) && types_match (_q120, _q50)))
																    {
																      {
																	tree _q111_pops[1];
																	if (gimple_nop_convert (_q111, _q111_pops, valueize))
																	  {
																	    tree _q140 = _q111_pops[0];
																	    if ((_q140 == _q51 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q51, 0) && types_match (_q140, _q51)))
																	      {
																		if (integer_zerop (_q21))
																		  {
																		    {
																		      tree _p1_pops[1];
																		      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		        {
																			  tree _q170 = _p1_pops[0];
																			  if ((_q170 == _q50 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q50, 0) && types_match (_q170, _q50)))
																			    {
																			      if ((_p2 == _q81 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q81, 0) && types_match (_p2, _q81)))
																				{
																				  {
																				    tree captures[3] ATTRIBUTE_UNUSED = { _q50, _q51, _q81 };
																				    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				      {
																					{
																					  res_ops[0] = captures[0];
																					  res_ops[1] = captures[1];
																					  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					  return true;
																					}
																				      }
																				  }
																			        }
																			    }
																		        }
																		    }
																		  }
																	      }
																	  }
																      }
																    }
															        }
															    }
															    break;
															  }
															default:;
															}
													          }
													        break;
													      default:;
													      }
													  }
												      }
												    }
												  if ((_q80 == _q51 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q51, 0) && types_match (_q80, _q51)))
												    {
												      {
													tree _q81_pops[1];
													if (gimple_nop_convert (_q81, _q81_pops, valueize))
													  {
													    tree _q100 = _q81_pops[0];
													    switch (TREE_CODE (_q100))
													      {
													      case SSA_NAME:
													        if (gimple *_d7 = get_def (valueize, _q100))
													          {
														    if (gassign *_a7 = dyn_cast <gassign *> (_d7))
														      switch (gimple_assign_rhs_code (_a7))
															{
															case PLUS_EXPR:
															  {
															    tree _q110 = gimple_assign_rhs1 (_a7);
															    _q110 = do_valueize (valueize, _q110);
															    tree _q111 = gimple_assign_rhs2 (_a7);
															    _q111 = do_valueize (valueize, _q111);
															    if (tree_swap_operands_p (_q110, _q111))
															      std::swap (_q110, _q111);
															    {
															      tree _q110_pops[1];
															      if (gimple_nop_convert (_q110, _q110_pops, valueize))
															        {
																  tree _q120 = _q110_pops[0];
																  if ((_q120 == _q51 && ! TREE_SIDE_EFFECTS (_q120)) || (operand_equal_p (_q120, _q51, 0) && types_match (_q120, _q51)))
																    {
																      {
																	tree _q111_pops[1];
																	if (gimple_nop_convert (_q111, _q111_pops, valueize))
																	  {
																	    tree _q140 = _q111_pops[0];
																	    if ((_q140 == _q50 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q50, 0) && types_match (_q140, _q50)))
																	      {
																		if (integer_zerop (_q21))
																		  {
																		    {
																		      tree _p1_pops[1];
																		      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		        {
																			  tree _q170 = _p1_pops[0];
																			  if ((_q170 == _q51 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q51, 0) && types_match (_q170, _q51)))
																			    {
																			      if ((_p2 == _q81 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q81, 0) && types_match (_p2, _q81)))
																				{
																				  {
																				    tree captures[3] ATTRIBUTE_UNUSED = { _q51, _q50, _q81 };
																				    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				      {
																					{
																					  res_ops[0] = captures[0];
																					  res_ops[1] = captures[1];
																					  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					  return true;
																					}
																				      }
																				  }
																			        }
																			    }
																		        }
																		    }
																		  }
																	      }
																	  }
																      }
																    }
															        }
															    }
															    break;
															  }
															default:;
															}
													          }
													        break;
													      default:;
													      }
													  }
												      }
												    }
												  {
												    tree _q80_pops[1];
												    if (gimple_nop_convert (_q80, _q80_pops, valueize))
												      {
													tree _q90 = _q80_pops[0];
													switch (TREE_CODE (_q90))
													  {
													  case SSA_NAME:
													    if (gimple *_d7 = get_def (valueize, _q90))
													      {
														if (gassign *_a7 = dyn_cast <gassign *> (_d7))
														  switch (gimple_assign_rhs_code (_a7))
														    {
														    case PLUS_EXPR:
														      {
															tree _q100 = gimple_assign_rhs1 (_a7);
															_q100 = do_valueize (valueize, _q100);
															tree _q101 = gimple_assign_rhs2 (_a7);
															_q101 = do_valueize (valueize, _q101);
															if (tree_swap_operands_p (_q100, _q101))
															  std::swap (_q100, _q101);
															{
															  tree _q100_pops[1];
															  if (gimple_nop_convert (_q100, _q100_pops, valueize))
															    {
															      tree _q110 = _q100_pops[0];
															      if ((_q110 == _q50 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q50, 0) && types_match (_q110, _q50)))
																{
																  {
																    tree _q101_pops[1];
																    if (gimple_nop_convert (_q101, _q101_pops, valueize))
																      {
																	tree _q130 = _q101_pops[0];
																	if ((_q130 == _q51 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q51, 0) && types_match (_q130, _q51)))
																	  {
																	    if ((_q81 == _q50 && ! TREE_SIDE_EFFECTS (_q81)) || (operand_equal_p (_q81, _q50, 0) && types_match (_q81, _q50)))
																	      {
																		if (integer_zerop (_q21))
																		  {
																		    {
																		      tree _p1_pops[1];
																		      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		        {
																			  tree _q170 = _p1_pops[0];
																			  if ((_q170 == _q50 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q50, 0) && types_match (_q170, _q50)))
																			    {
																			      if ((_p2 == _q80 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q80, 0) && types_match (_p2, _q80)))
																				{
																				  {
																				    tree captures[3] ATTRIBUTE_UNUSED = { _q50, _q51, _q80 };
																				    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				      {
																					{
																					  res_ops[0] = captures[0];
																					  res_ops[1] = captures[1];
																					  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					  return true;
																					}
																				      }
																				  }
																			        }
																			    }
																		        }
																		    }
																		  }
																	      }
																	  }
																      }
																  }
															        }
															      if ((_q110 == _q51 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q51, 0) && types_match (_q110, _q51)))
																{
																  {
																    tree _q101_pops[1];
																    if (gimple_nop_convert (_q101, _q101_pops, valueize))
																      {
																	tree _q130 = _q101_pops[0];
																	if ((_q130 == _q50 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q50, 0) && types_match (_q130, _q50)))
																	  {
																	    if ((_q81 == _q51 && ! TREE_SIDE_EFFECTS (_q81)) || (operand_equal_p (_q81, _q51, 0) && types_match (_q81, _q51)))
																	      {
																		if (integer_zerop (_q21))
																		  {
																		    {
																		      tree _p1_pops[1];
																		      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		        {
																			  tree _q170 = _p1_pops[0];
																			  if ((_q170 == _q51 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q51, 0) && types_match (_q170, _q51)))
																			    {
																			      if ((_p2 == _q80 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q80, 0) && types_match (_p2, _q80)))
																				{
																				  {
																				    tree captures[3] ATTRIBUTE_UNUSED = { _q51, _q50, _q80 };
																				    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				      {
																					{
																					  res_ops[0] = captures[0];
																					  res_ops[1] = captures[1];
																					  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					  return true;
																					}
																				      }
																				  }
																			        }
																			    }
																		        }
																		    }
																		  }
																	      }
																	  }
																      }
																  }
															        }
															    }
															}
														        break;
														      }
														    default:;
														    }
													      }
													    break;
												          default:;
												          }
												      }
												  }
											          break;
											        }
											      default:;
											      }
										        }
										      break;
										    default:;
										    }
									          break;
									        }
									      default:;
									      }
								        }
								      break;
								    default:;
								    }
							          break;
							        }
							      default:;
							      }
						        }
						      break;
						    default:;
						    }
					          break;
					        }
					      default:;
					      }
				        }
				      break;
				    default:;
				    }
			          break;
			        }
			      case GE_EXPR:
			        {
				  tree _q20 = gimple_assign_rhs1 (_a2);
				  _q20 = do_valueize (valueize, _q20);
				  tree _q21 = gimple_assign_rhs2 (_a2);
				  _q21 = do_valueize (valueize, _q21);
				  switch (TREE_CODE (_q20))
				    {
				    case SSA_NAME:
				      if (gimple *_d3 = get_def (valueize, _q20))
				        {
					  if (gassign *_a3 = dyn_cast <gassign *> (_d3))
					    switch (gimple_assign_rhs_code (_a3))
					      {
					      case BIT_AND_EXPR:
					        {
						  tree _q30 = gimple_assign_rhs1 (_a3);
						  _q30 = do_valueize (valueize, _q30);
						  tree _q31 = gimple_assign_rhs2 (_a3);
						  _q31 = do_valueize (valueize, _q31);
						  if (tree_swap_operands_p (_q30, _q31))
						    std::swap (_q30, _q31);
						  switch (TREE_CODE (_q30))
						    {
						    case SSA_NAME:
						      if (gimple *_d4 = get_def (valueize, _q30))
						        {
							  if (gassign *_a4 = dyn_cast <gassign *> (_d4))
							    switch (gimple_assign_rhs_code (_a4))
							      {
							      case BIT_XOR_EXPR:
							        {
								  tree _q40 = gimple_assign_rhs1 (_a4);
								  _q40 = do_valueize (valueize, _q40);
								  tree _q41 = gimple_assign_rhs2 (_a4);
								  _q41 = do_valueize (valueize, _q41);
								  if (tree_swap_operands_p (_q40, _q41))
								    std::swap (_q40, _q41);
								  {
								    tree _q41_pops[1];
								    if (gimple_nop_convert (_q41, _q41_pops, valueize))
								      {
									tree _q60 = _q41_pops[0];
									switch (TREE_CODE (_q60))
									  {
									  case SSA_NAME:
									    if (gimple *_d5 = get_def (valueize, _q60))
									      {
										if (gassign *_a5 = dyn_cast <gassign *> (_d5))
										  switch (gimple_assign_rhs_code (_a5))
										    {
										    case PLUS_EXPR:
										      {
											tree _q70 = gimple_assign_rhs1 (_a5);
											_q70 = do_valueize (valueize, _q70);
											tree _q71 = gimple_assign_rhs2 (_a5);
											_q71 = do_valueize (valueize, _q71);
											if (tree_swap_operands_p (_q70, _q71))
											  std::swap (_q70, _q71);
											{
											  tree _q70_pops[1];
											  if (gimple_nop_convert (_q70, _q70_pops, valueize))
											    {
											      tree _q80 = _q70_pops[0];
											      if ((_q80 == _q40 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q40, 0) && types_match (_q80, _q40)))
												{
												  {
												    tree _q71_pops[1];
												    if (gimple_nop_convert (_q71, _q71_pops, valueize))
												      {
													tree _q100 = _q71_pops[0];
													switch (TREE_CODE (_q31))
													  {
													  case SSA_NAME:
													    if (gimple *_d6 = get_def (valueize, _q31))
													      {
														if (gassign *_a6 = dyn_cast <gassign *> (_d6))
														  switch (gimple_assign_rhs_code (_a6))
														    {
														    case BIT_NOT_EXPR:
														      {
															tree _q120 = gimple_assign_rhs1 (_a6);
															_q120 = do_valueize (valueize, _q120);
															switch (TREE_CODE (_q120))
															  {
															  case SSA_NAME:
															    if (gimple *_d7 = get_def (valueize, _q120))
															      {
																if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																  switch (gimple_assign_rhs_code (_a7))
																    {
																    case BIT_XOR_EXPR:
																      {
																	tree _q130 = gimple_assign_rhs1 (_a7);
																	_q130 = do_valueize (valueize, _q130);
																	tree _q131 = gimple_assign_rhs2 (_a7);
																	_q131 = do_valueize (valueize, _q131);
																	if (tree_swap_operands_p (_q130, _q131))
																	  std::swap (_q130, _q131);
																	if ((_q130 == _q40 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q40, 0) && types_match (_q130, _q40)))
																	  {
																	    if ((_q131 == _q100 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q100, 0) && types_match (_q131, _q100)))
																	      {
																		if (integer_zerop (_q21))
																		  {
																		    if ((_p1 == _q41 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q41, 0) && types_match (_p1, _q41)))
																		      {
																			switch (TREE_CODE (_p2))
																			  {
																			  case SSA_NAME:
																			    if (gimple *_d8 = get_def (valueize, _p2))
																			      {
																				if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																				  switch (gimple_assign_rhs_code (_a8))
																				    {
																				    case BIT_XOR_EXPR:
																				      {
																					tree _q180 = gimple_assign_rhs1 (_a8);
																					_q180 = do_valueize (valueize, _q180);
																					tree _q181 = gimple_assign_rhs2 (_a8);
																					_q181 = do_valueize (valueize, _q181);
																					if (tree_swap_operands_p (_q180, _q181))
																					  std::swap (_q180, _q181);
																					switch (TREE_CODE (_q180))
																					  {
																					  case SSA_NAME:
																					    if (gimple *_d9 = get_def (valueize, _q180))
																					      {
																						if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																						  switch (gimple_assign_rhs_code (_a9))
																						    {
																						    case NEGATE_EXPR:
																						      {
																							tree _q190 = gimple_assign_rhs1 (_a9);
																							_q190 = do_valueize (valueize, _q190);
																							switch (TREE_CODE (_q190))
																							  {
																							  case SSA_NAME:
																							    if (gimple *_d10 = get_def (valueize, _q190))
																							      {
																								if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																								  switch (gimple_assign_rhs_code (_a10))
																								    {
																								    CASE_CONVERT:
																								      {
																									tree _q200 = gimple_assign_rhs1 (_a10);
																									_q200 = do_valueize (valueize, _q200);
																									switch (TREE_CODE (_q200))
																									  {
																									  case SSA_NAME:
																									    if (gimple *_d11 = get_def (valueize, _q200))
																									      {
																										if (gassign *_a11 = dyn_cast <gassign *> (_d11))
																										  switch (gimple_assign_rhs_code (_a11))
																										    {
																										    case LT_EXPR:
																										      {
																											tree _q210 = gimple_assign_rhs1 (_a11);
																											_q210 = do_valueize (valueize, _q210);
																											tree _q211 = gimple_assign_rhs2 (_a11);
																											_q211 = do_valueize (valueize, _q211);
																											if ((_q210 == _q40 && ! TREE_SIDE_EFFECTS (_q210)) || (operand_equal_p (_q210, _q40, 0) && types_match (_q210, _q40)))
																											  {
																											    if (integer_zerop (_q211))
																											      {
																												if (gimple_max_value (_q181, valueize))
																												  {
																												    {
																												      tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																												      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																													{
																													  {
																													    res_ops[0] = captures[0];
																													    res_ops[1] = captures[1];
																													    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													    return true;
																													  }
																													}
																												    }
																												  }
																											      }
																											  }
																										        break;
																										      }
																										    default:;
																										    }
																									      }
																									    break;
																								          default:;
																								          }
																								        break;
																								      }
																								    default:;
																								    }
																							      }
																							    break;
																						          default:;
																						          }
																						        break;
																						      }
																						    default:;
																						    }
																					      }
																					    break;
																				          default:;
																				          }
																				      if (gimple_max_value (_q180, valueize))
																					{
																					  switch (TREE_CODE (_q181))
																					    {
																					    case SSA_NAME:
																					      if (gimple *_d9 = get_def (valueize, _q181))
																					        {
																						  if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																						    switch (gimple_assign_rhs_code (_a9))
																						      {
																						      case NEGATE_EXPR:
																						        {
																							  tree _q200 = gimple_assign_rhs1 (_a9);
																							  _q200 = do_valueize (valueize, _q200);
																							  switch (TREE_CODE (_q200))
																							    {
																							    case SSA_NAME:
																							      if (gimple *_d10 = get_def (valueize, _q200))
																							        {
																								  if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																								    switch (gimple_assign_rhs_code (_a10))
																								      {
																								      CASE_CONVERT:
																								        {
																									  tree _q210 = gimple_assign_rhs1 (_a10);
																									  _q210 = do_valueize (valueize, _q210);
																									  switch (TREE_CODE (_q210))
																									    {
																									    case SSA_NAME:
																									      if (gimple *_d11 = get_def (valueize, _q210))
																									        {
																										  if (gassign *_a11 = dyn_cast <gassign *> (_d11))
																										    switch (gimple_assign_rhs_code (_a11))
																										      {
																										      case LT_EXPR:
																										        {
																											  tree _q220 = gimple_assign_rhs1 (_a11);
																											  _q220 = do_valueize (valueize, _q220);
																											  tree _q221 = gimple_assign_rhs2 (_a11);
																											  _q221 = do_valueize (valueize, _q221);
																											  if ((_q220 == _q40 && ! TREE_SIDE_EFFECTS (_q220)) || (operand_equal_p (_q220, _q40, 0) && types_match (_q220, _q40)))
																											    {
																											      if (integer_zerop (_q221))
																												{
																												  {
																												    tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																												    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												      {
																													{
																													  res_ops[0] = captures[0];
																													  res_ops[1] = captures[1];
																													  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													  return true;
																													}
																												      }
																												  }
																											        }
																											    }
																										          break;
																										        }
																										      default:;
																										      }
																									        }
																									      break;
																									    default:;
																									    }
																								          break;
																								        }
																								      default:;
																								      }
																							        }
																							      break;
																							    default:;
																							    }
																						          break;
																						        }
																						      default:;
																						      }
																					        }
																					      break;
																					    default:;
																					    }
																				        }
																				        break;
																				      }
																				    default:;
																				    }
																			      }
																			    break;
																		          default:;
																		          }
																		      }
																		  }
																	      }
																	  }
																	if ((_q130 == _q100 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q100, 0) && types_match (_q130, _q100)))
																	  {
																	    if ((_q131 == _q40 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q40, 0) && types_match (_q131, _q40)))
																	      {
																		if (integer_zerop (_q21))
																		  {
																		    if ((_p1 == _q41 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q41, 0) && types_match (_p1, _q41)))
																		      {
																			switch (TREE_CODE (_p2))
																			  {
																			  case SSA_NAME:
																			    if (gimple *_d8 = get_def (valueize, _p2))
																			      {
																				if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																				  switch (gimple_assign_rhs_code (_a8))
																				    {
																				    case BIT_XOR_EXPR:
																				      {
																					tree _q180 = gimple_assign_rhs1 (_a8);
																					_q180 = do_valueize (valueize, _q180);
																					tree _q181 = gimple_assign_rhs2 (_a8);
																					_q181 = do_valueize (valueize, _q181);
																					if (tree_swap_operands_p (_q180, _q181))
																					  std::swap (_q180, _q181);
																					switch (TREE_CODE (_q180))
																					  {
																					  case SSA_NAME:
																					    if (gimple *_d9 = get_def (valueize, _q180))
																					      {
																						if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																						  switch (gimple_assign_rhs_code (_a9))
																						    {
																						    case NEGATE_EXPR:
																						      {
																							tree _q190 = gimple_assign_rhs1 (_a9);
																							_q190 = do_valueize (valueize, _q190);
																							switch (TREE_CODE (_q190))
																							  {
																							  case SSA_NAME:
																							    if (gimple *_d10 = get_def (valueize, _q190))
																							      {
																								if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																								  switch (gimple_assign_rhs_code (_a10))
																								    {
																								    CASE_CONVERT:
																								      {
																									tree _q200 = gimple_assign_rhs1 (_a10);
																									_q200 = do_valueize (valueize, _q200);
																									switch (TREE_CODE (_q200))
																									  {
																									  case SSA_NAME:
																									    if (gimple *_d11 = get_def (valueize, _q200))
																									      {
																										if (gassign *_a11 = dyn_cast <gassign *> (_d11))
																										  switch (gimple_assign_rhs_code (_a11))
																										    {
																										    case LT_EXPR:
																										      {
																											tree _q210 = gimple_assign_rhs1 (_a11);
																											_q210 = do_valueize (valueize, _q210);
																											tree _q211 = gimple_assign_rhs2 (_a11);
																											_q211 = do_valueize (valueize, _q211);
																											if ((_q210 == _q40 && ! TREE_SIDE_EFFECTS (_q210)) || (operand_equal_p (_q210, _q40, 0) && types_match (_q210, _q40)))
																											  {
																											    if (integer_zerop (_q211))
																											      {
																												if (gimple_max_value (_q181, valueize))
																												  {
																												    {
																												      tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																												      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																													{
																													  {
																													    res_ops[0] = captures[0];
																													    res_ops[1] = captures[1];
																													    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													    return true;
																													  }
																													}
																												    }
																												  }
																											      }
																											  }
																										        break;
																										      }
																										    default:;
																										    }
																									      }
																									    break;
																								          default:;
																								          }
																								        break;
																								      }
																								    default:;
																								    }
																							      }
																							    break;
																						          default:;
																						          }
																						        break;
																						      }
																						    default:;
																						    }
																					      }
																					    break;
																				          default:;
																				          }
																				      if (gimple_max_value (_q180, valueize))
																					{
																					  switch (TREE_CODE (_q181))
																					    {
																					    case SSA_NAME:
																					      if (gimple *_d9 = get_def (valueize, _q181))
																					        {
																						  if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																						    switch (gimple_assign_rhs_code (_a9))
																						      {
																						      case NEGATE_EXPR:
																						        {
																							  tree _q200 = gimple_assign_rhs1 (_a9);
																							  _q200 = do_valueize (valueize, _q200);
																							  switch (TREE_CODE (_q200))
																							    {
																							    case SSA_NAME:
																							      if (gimple *_d10 = get_def (valueize, _q200))
																							        {
																								  if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																								    switch (gimple_assign_rhs_code (_a10))
																								      {
																								      CASE_CONVERT:
																								        {
																									  tree _q210 = gimple_assign_rhs1 (_a10);
																									  _q210 = do_valueize (valueize, _q210);
																									  switch (TREE_CODE (_q210))
																									    {
																									    case SSA_NAME:
																									      if (gimple *_d11 = get_def (valueize, _q210))
																									        {
																										  if (gassign *_a11 = dyn_cast <gassign *> (_d11))
																										    switch (gimple_assign_rhs_code (_a11))
																										      {
																										      case LT_EXPR:
																										        {
																											  tree _q220 = gimple_assign_rhs1 (_a11);
																											  _q220 = do_valueize (valueize, _q220);
																											  tree _q221 = gimple_assign_rhs2 (_a11);
																											  _q221 = do_valueize (valueize, _q221);
																											  if ((_q220 == _q40 && ! TREE_SIDE_EFFECTS (_q220)) || (operand_equal_p (_q220, _q40, 0) && types_match (_q220, _q40)))
																											    {
																											      if (integer_zerop (_q221))
																												{
																												  {
																												    tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																												    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												      {
																													{
																													  res_ops[0] = captures[0];
																													  res_ops[1] = captures[1];
																													  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													  return true;
																													}
																												      }
																												  }
																											        }
																											    }
																										          break;
																										        }
																										      default:;
																										      }
																									        }
																									      break;
																									    default:;
																									    }
																								          break;
																								        }
																								      default:;
																								      }
																							        }
																							      break;
																							    default:;
																							    }
																						          break;
																						        }
																						      default:;
																						      }
																					        }
																					      break;
																					    default:;
																					    }
																				        }
																				        break;
																				      }
																				    default:;
																				    }
																			      }
																			    break;
																		          default:;
																		          }
																		      }
																		  }
																	      }
																	  }
																        break;
																      }
																    default:;
																    }
															      }
															    break;
														          default:;
														          }
														        break;
														      }
														    default:;
														    }
													      }
													    break;
												          default:;
												          }
												      }
												  }
											        }
											    }
											}
										        break;
										      }
										    default:;
										    }
									      }
									    break;
								          default:;
								          }
								      }
								  }
							          break;
							        }
							      case BIT_NOT_EXPR:
							        {
								  tree _q40 = gimple_assign_rhs1 (_a4);
								  _q40 = do_valueize (valueize, _q40);
								  switch (TREE_CODE (_q40))
								    {
								    case SSA_NAME:
								      if (gimple *_d5 = get_def (valueize, _q40))
								        {
									  if (gassign *_a5 = dyn_cast <gassign *> (_d5))
									    switch (gimple_assign_rhs_code (_a5))
									      {
									      case BIT_XOR_EXPR:
									        {
										  tree _q50 = gimple_assign_rhs1 (_a5);
										  _q50 = do_valueize (valueize, _q50);
										  tree _q51 = gimple_assign_rhs2 (_a5);
										  _q51 = do_valueize (valueize, _q51);
										  if (tree_swap_operands_p (_q50, _q51))
										    std::swap (_q50, _q51);
										  switch (TREE_CODE (_q31))
										    {
										    case SSA_NAME:
										      if (gimple *_d6 = get_def (valueize, _q31))
										        {
											  if (gassign *_a6 = dyn_cast <gassign *> (_d6))
											    switch (gimple_assign_rhs_code (_a6))
											      {
											      case BIT_XOR_EXPR:
											        {
												  tree _q80 = gimple_assign_rhs1 (_a6);
												  _q80 = do_valueize (valueize, _q80);
												  tree _q81 = gimple_assign_rhs2 (_a6);
												  _q81 = do_valueize (valueize, _q81);
												  if (tree_swap_operands_p (_q80, _q81))
												    std::swap (_q80, _q81);
												  if ((_q80 == _q50 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q50, 0) && types_match (_q80, _q50)))
												    {
												      {
													tree _q81_pops[1];
													if (gimple_nop_convert (_q81, _q81_pops, valueize))
													  {
													    tree _q100 = _q81_pops[0];
													    switch (TREE_CODE (_q100))
													      {
													      case SSA_NAME:
													        if (gimple *_d7 = get_def (valueize, _q100))
													          {
														    if (gassign *_a7 = dyn_cast <gassign *> (_d7))
														      switch (gimple_assign_rhs_code (_a7))
															{
															case PLUS_EXPR:
															  {
															    tree _q110 = gimple_assign_rhs1 (_a7);
															    _q110 = do_valueize (valueize, _q110);
															    tree _q111 = gimple_assign_rhs2 (_a7);
															    _q111 = do_valueize (valueize, _q111);
															    if (tree_swap_operands_p (_q110, _q111))
															      std::swap (_q110, _q111);
															    {
															      tree _q110_pops[1];
															      if (gimple_nop_convert (_q110, _q110_pops, valueize))
															        {
																  tree _q120 = _q110_pops[0];
																  if ((_q120 == _q50 && ! TREE_SIDE_EFFECTS (_q120)) || (operand_equal_p (_q120, _q50, 0) && types_match (_q120, _q50)))
																    {
																      {
																	tree _q111_pops[1];
																	if (gimple_nop_convert (_q111, _q111_pops, valueize))
																	  {
																	    tree _q140 = _q111_pops[0];
																	    if ((_q140 == _q51 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q51, 0) && types_match (_q140, _q51)))
																	      {
																		if (integer_zerop (_q21))
																		  {
																		    if ((_p1 == _q81 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q81, 0) && types_match (_p1, _q81)))
																		      {
																			switch (TREE_CODE (_p2))
																			  {
																			  case SSA_NAME:
																			    if (gimple *_d8 = get_def (valueize, _p2))
																			      {
																				if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																				  switch (gimple_assign_rhs_code (_a8))
																				    {
																				    case BIT_XOR_EXPR:
																				      {
																					tree _q180 = gimple_assign_rhs1 (_a8);
																					_q180 = do_valueize (valueize, _q180);
																					tree _q181 = gimple_assign_rhs2 (_a8);
																					_q181 = do_valueize (valueize, _q181);
																					if (tree_swap_operands_p (_q180, _q181))
																					  std::swap (_q180, _q181);
																					switch (TREE_CODE (_q180))
																					  {
																					  case SSA_NAME:
																					    if (gimple *_d9 = get_def (valueize, _q180))
																					      {
																						if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																						  switch (gimple_assign_rhs_code (_a9))
																						    {
																						    case NEGATE_EXPR:
																						      {
																							tree _q190 = gimple_assign_rhs1 (_a9);
																							_q190 = do_valueize (valueize, _q190);
																							switch (TREE_CODE (_q190))
																							  {
																							  case SSA_NAME:
																							    if (gimple *_d10 = get_def (valueize, _q190))
																							      {
																								if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																								  switch (gimple_assign_rhs_code (_a10))
																								    {
																								    CASE_CONVERT:
																								      {
																									tree _q200 = gimple_assign_rhs1 (_a10);
																									_q200 = do_valueize (valueize, _q200);
																									switch (TREE_CODE (_q200))
																									  {
																									  case SSA_NAME:
																									    if (gimple *_d11 = get_def (valueize, _q200))
																									      {
																										if (gassign *_a11 = dyn_cast <gassign *> (_d11))
																										  switch (gimple_assign_rhs_code (_a11))
																										    {
																										    case LT_EXPR:
																										      {
																											tree _q210 = gimple_assign_rhs1 (_a11);
																											_q210 = do_valueize (valueize, _q210);
																											tree _q211 = gimple_assign_rhs2 (_a11);
																											_q211 = do_valueize (valueize, _q211);
																											if ((_q210 == _q50 && ! TREE_SIDE_EFFECTS (_q210)) || (operand_equal_p (_q210, _q50, 0) && types_match (_q210, _q50)))
																											  {
																											    if (integer_zerop (_q211))
																											      {
																												if (gimple_max_value (_q181, valueize))
																												  {
																												    {
																												      tree captures[3] ATTRIBUTE_UNUSED = { _q50, _q51, _q81 };
																												      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																													{
																													  {
																													    res_ops[0] = captures[0];
																													    res_ops[1] = captures[1];
																													    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													    return true;
																													  }
																													}
																												    }
																												  }
																											      }
																											  }
																										        break;
																										      }
																										    default:;
																										    }
																									      }
																									    break;
																								          default:;
																								          }
																								        break;
																								      }
																								    default:;
																								    }
																							      }
																							    break;
																						          default:;
																						          }
																						        break;
																						      }
																						    default:;
																						    }
																					      }
																					    break;
																				          default:;
																				          }
																				      if (gimple_max_value (_q180, valueize))
																					{
																					  switch (TREE_CODE (_q181))
																					    {
																					    case SSA_NAME:
																					      if (gimple *_d9 = get_def (valueize, _q181))
																					        {
																						  if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																						    switch (gimple_assign_rhs_code (_a9))
																						      {
																						      case NEGATE_EXPR:
																						        {
																							  tree _q200 = gimple_assign_rhs1 (_a9);
																							  _q200 = do_valueize (valueize, _q200);
																							  switch (TREE_CODE (_q200))
																							    {
																							    case SSA_NAME:
																							      if (gimple *_d10 = get_def (valueize, _q200))
																							        {
																								  if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																								    switch (gimple_assign_rhs_code (_a10))
																								      {
																								      CASE_CONVERT:
																								        {
																									  tree _q210 = gimple_assign_rhs1 (_a10);
																									  _q210 = do_valueize (valueize, _q210);
																									  switch (TREE_CODE (_q210))
																									    {
																									    case SSA_NAME:
																									      if (gimple *_d11 = get_def (valueize, _q210))
																									        {
																										  if (gassign *_a11 = dyn_cast <gassign *> (_d11))
																										    switch (gimple_assign_rhs_code (_a11))
																										      {
																										      case LT_EXPR:
																										        {
																											  tree _q220 = gimple_assign_rhs1 (_a11);
																											  _q220 = do_valueize (valueize, _q220);
																											  tree _q221 = gimple_assign_rhs2 (_a11);
																											  _q221 = do_valueize (valueize, _q221);
																											  if ((_q220 == _q50 && ! TREE_SIDE_EFFECTS (_q220)) || (operand_equal_p (_q220, _q50, 0) && types_match (_q220, _q50)))
																											    {
																											      if (integer_zerop (_q221))
																												{
																												  {
																												    tree captures[3] ATTRIBUTE_UNUSED = { _q50, _q51, _q81 };
																												    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												      {
																													{
																													  res_ops[0] = captures[0];
																													  res_ops[1] = captures[1];
																													  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													  return true;
																													}
																												      }
																												  }
																											        }
																											    }
																										          break;
																										        }
																										      default:;
																										      }
																									        }
																									      break;
																									    default:;
																									    }
																								          break;
																								        }
																								      default:;
																								      }
																							        }
																							      break;
																							    default:;
																							    }
																						          break;
																						        }
																						      default:;
																						      }
																					        }
																					      break;
																					    default:;
																					    }
																				        }
																				        break;
																				      }
																				    default:;
																				    }
																			      }
																			    break;
																		          default:;
																		          }
																		      }
																		  }
																	      }
																	  }
																      }
																    }
															        }
															    }
															    break;
															  }
															default:;
															}
													          }
													        break;
													      default:;
													      }
													  }
												      }
												    }
												  if ((_q80 == _q51 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q51, 0) && types_match (_q80, _q51)))
												    {
												      {
													tree _q81_pops[1];
													if (gimple_nop_convert (_q81, _q81_pops, valueize))
													  {
													    tree _q100 = _q81_pops[0];
													    switch (TREE_CODE (_q100))
													      {
													      case SSA_NAME:
													        if (gimple *_d7 = get_def (valueize, _q100))
													          {
														    if (gassign *_a7 = dyn_cast <gassign *> (_d7))
														      switch (gimple_assign_rhs_code (_a7))
															{
															case PLUS_EXPR:
															  {
															    tree _q110 = gimple_assign_rhs1 (_a7);
															    _q110 = do_valueize (valueize, _q110);
															    tree _q111 = gimple_assign_rhs2 (_a7);
															    _q111 = do_valueize (valueize, _q111);
															    if (tree_swap_operands_p (_q110, _q111))
															      std::swap (_q110, _q111);
															    {
															      tree _q110_pops[1];
															      if (gimple_nop_convert (_q110, _q110_pops, valueize))
															        {
																  tree _q120 = _q110_pops[0];
																  if ((_q120 == _q51 && ! TREE_SIDE_EFFECTS (_q120)) || (operand_equal_p (_q120, _q51, 0) && types_match (_q120, _q51)))
																    {
																      {
																	tree _q111_pops[1];
																	if (gimple_nop_convert (_q111, _q111_pops, valueize))
																	  {
																	    tree _q140 = _q111_pops[0];
																	    if ((_q140 == _q50 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q50, 0) && types_match (_q140, _q50)))
																	      {
																		if (integer_zerop (_q21))
																		  {
																		    if ((_p1 == _q81 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q81, 0) && types_match (_p1, _q81)))
																		      {
																			switch (TREE_CODE (_p2))
																			  {
																			  case SSA_NAME:
																			    if (gimple *_d8 = get_def (valueize, _p2))
																			      {
																				if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																				  switch (gimple_assign_rhs_code (_a8))
																				    {
																				    case BIT_XOR_EXPR:
																				      {
																					tree _q180 = gimple_assign_rhs1 (_a8);
																					_q180 = do_valueize (valueize, _q180);
																					tree _q181 = gimple_assign_rhs2 (_a8);
																					_q181 = do_valueize (valueize, _q181);
																					if (tree_swap_operands_p (_q180, _q181))
																					  std::swap (_q180, _q181);
																					switch (TREE_CODE (_q180))
																					  {
																					  case SSA_NAME:
																					    if (gimple *_d9 = get_def (valueize, _q180))
																					      {
																						if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																						  switch (gimple_assign_rhs_code (_a9))
																						    {
																						    case NEGATE_EXPR:
																						      {
																							tree _q190 = gimple_assign_rhs1 (_a9);
																							_q190 = do_valueize (valueize, _q190);
																							switch (TREE_CODE (_q190))
																							  {
																							  case SSA_NAME:
																							    if (gimple *_d10 = get_def (valueize, _q190))
																							      {
																								if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																								  switch (gimple_assign_rhs_code (_a10))
																								    {
																								    CASE_CONVERT:
																								      {
																									tree _q200 = gimple_assign_rhs1 (_a10);
																									_q200 = do_valueize (valueize, _q200);
																									switch (TREE_CODE (_q200))
																									  {
																									  case SSA_NAME:
																									    if (gimple *_d11 = get_def (valueize, _q200))
																									      {
																										if (gassign *_a11 = dyn_cast <gassign *> (_d11))
																										  switch (gimple_assign_rhs_code (_a11))
																										    {
																										    case LT_EXPR:
																										      {
																											tree _q210 = gimple_assign_rhs1 (_a11);
																											_q210 = do_valueize (valueize, _q210);
																											tree _q211 = gimple_assign_rhs2 (_a11);
																											_q211 = do_valueize (valueize, _q211);
																											if ((_q210 == _q51 && ! TREE_SIDE_EFFECTS (_q210)) || (operand_equal_p (_q210, _q51, 0) && types_match (_q210, _q51)))
																											  {
																											    if (integer_zerop (_q211))
																											      {
																												if (gimple_max_value (_q181, valueize))
																												  {
																												    {
																												      tree captures[3] ATTRIBUTE_UNUSED = { _q51, _q50, _q81 };
																												      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																													{
																													  {
																													    res_ops[0] = captures[0];
																													    res_ops[1] = captures[1];
																													    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													    return true;
																													  }
																													}
																												    }
																												  }
																											      }
																											  }
																										        break;
																										      }
																										    default:;
																										    }
																									      }
																									    break;
																								          default:;
																								          }
																								        break;
																								      }
																								    default:;
																								    }
																							      }
																							    break;
																						          default:;
																						          }
																						        break;
																						      }
																						    default:;
																						    }
																					      }
																					    break;
																				          default:;
																				          }
																				      if (gimple_max_value (_q180, valueize))
																					{
																					  switch (TREE_CODE (_q181))
																					    {
																					    case SSA_NAME:
																					      if (gimple *_d9 = get_def (valueize, _q181))
																					        {
																						  if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																						    switch (gimple_assign_rhs_code (_a9))
																						      {
																						      case NEGATE_EXPR:
																						        {
																							  tree _q200 = gimple_assign_rhs1 (_a9);
																							  _q200 = do_valueize (valueize, _q200);
																							  switch (TREE_CODE (_q200))
																							    {
																							    case SSA_NAME:
																							      if (gimple *_d10 = get_def (valueize, _q200))
																							        {
																								  if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																								    switch (gimple_assign_rhs_code (_a10))
																								      {
																								      CASE_CONVERT:
																								        {
																									  tree _q210 = gimple_assign_rhs1 (_a10);
																									  _q210 = do_valueize (valueize, _q210);
																									  switch (TREE_CODE (_q210))
																									    {
																									    case SSA_NAME:
																									      if (gimple *_d11 = get_def (valueize, _q210))
																									        {
																										  if (gassign *_a11 = dyn_cast <gassign *> (_d11))
																										    switch (gimple_assign_rhs_code (_a11))
																										      {
																										      case LT_EXPR:
																										        {
																											  tree _q220 = gimple_assign_rhs1 (_a11);
																											  _q220 = do_valueize (valueize, _q220);
																											  tree _q221 = gimple_assign_rhs2 (_a11);
																											  _q221 = do_valueize (valueize, _q221);
																											  if ((_q220 == _q51 && ! TREE_SIDE_EFFECTS (_q220)) || (operand_equal_p (_q220, _q51, 0) && types_match (_q220, _q51)))
																											    {
																											      if (integer_zerop (_q221))
																												{
																												  {
																												    tree captures[3] ATTRIBUTE_UNUSED = { _q51, _q50, _q81 };
																												    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												      {
																													{
																													  res_ops[0] = captures[0];
																													  res_ops[1] = captures[1];
																													  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													  return true;
																													}
																												      }
																												  }
																											        }
																											    }
																										          break;
																										        }
																										      default:;
																										      }
																									        }
																									      break;
																									    default:;
																									    }
																								          break;
																								        }
																								      default:;
																								      }
																							        }
																							      break;
																							    default:;
																							    }
																						          break;
																						        }
																						      default:;
																						      }
																					        }
																					      break;
																					    default:;
																					    }
																				        }
																				        break;
																				      }
																				    default:;
																				    }
																			      }
																			    break;
																		          default:;
																		          }
																		      }
																		  }
																	      }
																	  }
																      }
																    }
															        }
															    }
															    break;
															  }
															default:;
															}
													          }
													        break;
													      default:;
													      }
													  }
												      }
												    }
											          break;
											        }
											      default:;
											      }
										        }
										      break;
										    default:;
										    }
									          break;
									        }
									      default:;
									      }
								        }
								      break;
								    default:;
								    }
							          break;
							        }
							      default:;
							      }
						        }
						      break;
						    default:;
						    }
					          break;
					        }
					      default:;
					      }
				        }
				      break;
				    default:;
				    }
			          break;
			        }
			      case BIT_AND_EXPR:
			        {
				  tree _q20 = gimple_assign_rhs1 (_a2);
				  _q20 = do_valueize (valueize, _q20);
				  tree _q21 = gimple_assign_rhs2 (_a2);
				  _q21 = do_valueize (valueize, _q21);
				  if (tree_swap_operands_p (_q20, _q21))
				    std::swap (_q20, _q21);
				  switch (TREE_CODE (_q20))
				    {
				    case SSA_NAME:
				      if (gimple *_d3 = get_def (valueize, _q20))
				        {
					  if (gassign *_a3 = dyn_cast <gassign *> (_d3))
					    switch (gimple_assign_rhs_code (_a3))
					      {
					      case LT_EXPR:
					        {
						  tree _q30 = gimple_assign_rhs1 (_a3);
						  _q30 = do_valueize (valueize, _q30);
						  tree _q31 = gimple_assign_rhs2 (_a3);
						  _q31 = do_valueize (valueize, _q31);
						  switch (TREE_CODE (_q30))
						    {
						    case SSA_NAME:
						      if (gimple *_d4 = get_def (valueize, _q30))
						        {
							  if (gassign *_a4 = dyn_cast <gassign *> (_d4))
							    switch (gimple_assign_rhs_code (_a4))
							      {
							      case BIT_XOR_EXPR:
							        {
								  tree _q40 = gimple_assign_rhs1 (_a4);
								  _q40 = do_valueize (valueize, _q40);
								  tree _q41 = gimple_assign_rhs2 (_a4);
								  _q41 = do_valueize (valueize, _q41);
								  if (tree_swap_operands_p (_q40, _q41))
								    std::swap (_q40, _q41);
								  {
								    tree _q41_pops[1];
								    if (gimple_nop_convert (_q41, _q41_pops, valueize))
								      {
									tree _q60 = _q41_pops[0];
									switch (TREE_CODE (_q60))
									  {
									  case SSA_NAME:
									    if (gimple *_d5 = get_def (valueize, _q60))
									      {
										if (gassign *_a5 = dyn_cast <gassign *> (_d5))
										  switch (gimple_assign_rhs_code (_a5))
										    {
										    case PLUS_EXPR:
										      {
											tree _q70 = gimple_assign_rhs1 (_a5);
											_q70 = do_valueize (valueize, _q70);
											tree _q71 = gimple_assign_rhs2 (_a5);
											_q71 = do_valueize (valueize, _q71);
											if (tree_swap_operands_p (_q70, _q71))
											  std::swap (_q70, _q71);
											{
											  tree _q70_pops[1];
											  if (gimple_nop_convert (_q70, _q70_pops, valueize))
											    {
											      tree _q80 = _q70_pops[0];
											      if ((_q80 == _q40 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q40, 0) && types_match (_q80, _q40)))
												{
												  {
												    tree _q71_pops[1];
												    if (gimple_nop_convert (_q71, _q71_pops, valueize))
												      {
													tree _q100 = _q71_pops[0];
													if (integer_zerop (_q31))
													  {
													    switch (TREE_CODE (_q21))
													      {
													      case SSA_NAME:
													        if (gimple *_d6 = get_def (valueize, _q21))
													          {
														    if (gassign *_a6 = dyn_cast <gassign *> (_d6))
														      switch (gimple_assign_rhs_code (_a6))
															{
															case GE_EXPR:
															  {
															    tree _q130 = gimple_assign_rhs1 (_a6);
															    _q130 = do_valueize (valueize, _q130);
															    tree _q131 = gimple_assign_rhs2 (_a6);
															    _q131 = do_valueize (valueize, _q131);
															    switch (TREE_CODE (_q130))
															      {
															      case SSA_NAME:
															        if (gimple *_d7 = get_def (valueize, _q130))
															          {
																    if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																      switch (gimple_assign_rhs_code (_a7))
																	{
																	case BIT_XOR_EXPR:
																	  {
																	    tree _q140 = gimple_assign_rhs1 (_a7);
																	    _q140 = do_valueize (valueize, _q140);
																	    tree _q141 = gimple_assign_rhs2 (_a7);
																	    _q141 = do_valueize (valueize, _q141);
																	    if (tree_swap_operands_p (_q140, _q141))
																	      std::swap (_q140, _q141);
																	    if ((_q140 == _q40 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q40, 0) && types_match (_q140, _q40)))
																	      {
																		if ((_q141 == _q100 && ! TREE_SIDE_EFFECTS (_q141)) || (operand_equal_p (_q141, _q100, 0) && types_match (_q141, _q100)))
																		  {
																		    if (integer_zerop (_q131))
																		      {
																			{
																			  tree _p1_pops[1];
																			  if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																			    {
																			      tree _q180 = _p1_pops[0];
																			      if ((_q180 == _q40 && ! TREE_SIDE_EFFECTS (_q180)) || (operand_equal_p (_q180, _q40, 0) && types_match (_q180, _q40)))
																				{
																				  if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																				    {
																				      {
																					tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																					if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																					  {
																					    {
																					      res_ops[0] = captures[0];
																					      res_ops[1] = captures[1];
																					      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 74, __FILE__, __LINE__, false);
																					      return true;
																					    }
																					  }
																				      }
																				    }
																			        }
																			    }
																			}
																		      }
																		  }
																	      }
																	    if ((_q140 == _q100 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q100, 0) && types_match (_q140, _q100)))
																	      {
																		if ((_q141 == _q40 && ! TREE_SIDE_EFFECTS (_q141)) || (operand_equal_p (_q141, _q40, 0) && types_match (_q141, _q40)))
																		  {
																		    if (integer_zerop (_q131))
																		      {
																			{
																			  tree _p1_pops[1];
																			  if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																			    {
																			      tree _q180 = _p1_pops[0];
																			      if ((_q180 == _q40 && ! TREE_SIDE_EFFECTS (_q180)) || (operand_equal_p (_q180, _q40, 0) && types_match (_q180, _q40)))
																				{
																				  if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																				    {
																				      {
																					tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																					if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																					  {
																					    {
																					      res_ops[0] = captures[0];
																					      res_ops[1] = captures[1];
																					      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 74, __FILE__, __LINE__, false);
																					      return true;
																					    }
																					  }
																				      }
																				    }
																			        }
																			    }
																			}
																		      }
																		  }
																	      }
																	    break;
																	  }
																	default:;
																	}
															          }
															        break;
															      default:;
															      }
															    break;
															  }
															case BIT_NOT_EXPR:
															  {
															    tree _q130 = gimple_assign_rhs1 (_a6);
															    _q130 = do_valueize (valueize, _q130);
															    switch (TREE_CODE (_q130))
															      {
															      case SSA_NAME:
															        if (gimple *_d7 = get_def (valueize, _q130))
															          {
																    if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																      switch (gimple_assign_rhs_code (_a7))
																	{
																	case LT_EXPR:
																	  {
																	    tree _q140 = gimple_assign_rhs1 (_a7);
																	    _q140 = do_valueize (valueize, _q140);
																	    tree _q141 = gimple_assign_rhs2 (_a7);
																	    _q141 = do_valueize (valueize, _q141);
																	    switch (TREE_CODE (_q140))
																	      {
																	      case SSA_NAME:
																	        if (gimple *_d8 = get_def (valueize, _q140))
																	          {
																		    if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																		      switch (gimple_assign_rhs_code (_a8))
																			{
																			case BIT_XOR_EXPR:
																			  {
																			    tree _q150 = gimple_assign_rhs1 (_a8);
																			    _q150 = do_valueize (valueize, _q150);
																			    tree _q151 = gimple_assign_rhs2 (_a8);
																			    _q151 = do_valueize (valueize, _q151);
																			    if (tree_swap_operands_p (_q150, _q151))
																			      std::swap (_q150, _q151);
																			    if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																			      {
																				if ((_q151 == _q100 && ! TREE_SIDE_EFFECTS (_q151)) || (operand_equal_p (_q151, _q100, 0) && types_match (_q151, _q100)))
																				  {
																				    if (integer_zerop (_q141))
																				      {
																					{
																					  tree _p1_pops[1];
																					  if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																					    {
																					      tree _q190 = _p1_pops[0];
																					      if ((_q190 == _q40 && ! TREE_SIDE_EFFECTS (_q190)) || (operand_equal_p (_q190, _q40, 0) && types_match (_q190, _q40)))
																						{
																						  if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																						    {
																						      {
																							tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																							if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																							  {
																							    {
																							      res_ops[0] = captures[0];
																							      res_ops[1] = captures[1];
																							      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 75, __FILE__, __LINE__, false);
																							      return true;
																							    }
																							  }
																						      }
																						    }
																					        }
																					    }
																					}
																				      }
																				  }
																			      }
																			    if ((_q150 == _q100 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q100, 0) && types_match (_q150, _q100)))
																			      {
																				if ((_q151 == _q40 && ! TREE_SIDE_EFFECTS (_q151)) || (operand_equal_p (_q151, _q40, 0) && types_match (_q151, _q40)))
																				  {
																				    if (integer_zerop (_q141))
																				      {
																					{
																					  tree _p1_pops[1];
																					  if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																					    {
																					      tree _q190 = _p1_pops[0];
																					      if ((_q190 == _q40 && ! TREE_SIDE_EFFECTS (_q190)) || (operand_equal_p (_q190, _q40, 0) && types_match (_q190, _q40)))
																						{
																						  if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																						    {
																						      {
																							tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																							if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																							  {
																							    {
																							      res_ops[0] = captures[0];
																							      res_ops[1] = captures[1];
																							      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 75, __FILE__, __LINE__, false);
																							      return true;
																							    }
																							  }
																						      }
																						    }
																					        }
																					    }
																					}
																				      }
																				  }
																			      }
																			    break;
																			  }
																			default:;
																			}
																	          }
																	        break;
																	      default:;
																	      }
																	    break;
																	  }
																	default:;
																	}
															          }
															        break;
															      default:;
															      }
															    break;
															  }
															default:;
															}
													          }
													        break;
													      default:;
													      }
													  }
												      }
												  }
											        }
											    }
											}
										        break;
										      }
										    default:;
										    }
									      }
									    break;
								          default:;
								          }
								      }
								  }
							          break;
							        }
							      default:;
							      }
						        }
						      break;
						    default:;
						    }
					          break;
					        }
					      case GE_EXPR:
					        {
						  tree _q30 = gimple_assign_rhs1 (_a3);
						  _q30 = do_valueize (valueize, _q30);
						  tree _q31 = gimple_assign_rhs2 (_a3);
						  _q31 = do_valueize (valueize, _q31);
						  switch (TREE_CODE (_q30))
						    {
						    case SSA_NAME:
						      if (gimple *_d4 = get_def (valueize, _q30))
						        {
							  if (gassign *_a4 = dyn_cast <gassign *> (_d4))
							    switch (gimple_assign_rhs_code (_a4))
							      {
							      case BIT_XOR_EXPR:
							        {
								  tree _q40 = gimple_assign_rhs1 (_a4);
								  _q40 = do_valueize (valueize, _q40);
								  tree _q41 = gimple_assign_rhs2 (_a4);
								  _q41 = do_valueize (valueize, _q41);
								  if (tree_swap_operands_p (_q40, _q41))
								    std::swap (_q40, _q41);
								  if (integer_zerop (_q31))
								    {
								      switch (TREE_CODE (_q21))
								        {
									case SSA_NAME:
									  if (gimple *_d5 = get_def (valueize, _q21))
									    {
									      if (gassign *_a5 = dyn_cast <gassign *> (_d5))
									        switch (gimple_assign_rhs_code (_a5))
										  {
										  case LT_EXPR:
										    {
										      tree _q80 = gimple_assign_rhs1 (_a5);
										      _q80 = do_valueize (valueize, _q80);
										      tree _q81 = gimple_assign_rhs2 (_a5);
										      _q81 = do_valueize (valueize, _q81);
										      switch (TREE_CODE (_q80))
										        {
											case SSA_NAME:
											  if (gimple *_d6 = get_def (valueize, _q80))
											    {
											      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
											        switch (gimple_assign_rhs_code (_a6))
												  {
												  case BIT_XOR_EXPR:
												    {
												      tree _q90 = gimple_assign_rhs1 (_a6);
												      _q90 = do_valueize (valueize, _q90);
												      tree _q91 = gimple_assign_rhs2 (_a6);
												      _q91 = do_valueize (valueize, _q91);
												      if (tree_swap_operands_p (_q90, _q91))
												        std::swap (_q90, _q91);
												      if ((_q90 == _q40 && ! TREE_SIDE_EFFECTS (_q90)) || (operand_equal_p (_q90, _q40, 0) && types_match (_q90, _q40)))
													{
													  {
													    tree _q91_pops[1];
													    if (gimple_nop_convert (_q91, _q91_pops, valueize))
													      {
														tree _q110 = _q91_pops[0];
														switch (TREE_CODE (_q110))
														  {
														  case SSA_NAME:
														    if (gimple *_d7 = get_def (valueize, _q110))
														      {
															if (gassign *_a7 = dyn_cast <gassign *> (_d7))
															  switch (gimple_assign_rhs_code (_a7))
															    {
															    case PLUS_EXPR:
															      {
																tree _q120 = gimple_assign_rhs1 (_a7);
																_q120 = do_valueize (valueize, _q120);
																tree _q121 = gimple_assign_rhs2 (_a7);
																_q121 = do_valueize (valueize, _q121);
																if (tree_swap_operands_p (_q120, _q121))
																  std::swap (_q120, _q121);
																{
																  tree _q120_pops[1];
																  if (gimple_nop_convert (_q120, _q120_pops, valueize))
																    {
																      tree _q130 = _q120_pops[0];
																      if ((_q130 == _q40 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q40, 0) && types_match (_q130, _q40)))
																	{
																	  {
																	    tree _q121_pops[1];
																	    if (gimple_nop_convert (_q121, _q121_pops, valueize))
																	      {
																		tree _q150 = _q121_pops[0];
																		if ((_q150 == _q41 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q41, 0) && types_match (_q150, _q41)))
																		  {
																		    if (integer_zerop (_q81))
																		      {
																			{
																			  tree _p1_pops[1];
																			  if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																			    {
																			      tree _q180 = _p1_pops[0];
																			      if ((_q180 == _q40 && ! TREE_SIDE_EFFECTS (_q180)) || (operand_equal_p (_q180, _q40, 0) && types_match (_q180, _q40)))
																				{
																				  if ((_p2 == _q91 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q91, 0) && types_match (_p2, _q91)))
																				    {
																				      {
																					tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q41, _q91 };
																					if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																					  {
																					    {
																					      res_ops[0] = captures[0];
																					      res_ops[1] = captures[1];
																					      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 74, __FILE__, __LINE__, false);
																					      return true;
																					    }
																					  }
																				      }
																				    }
																			        }
																			    }
																			}
																		      }
																		  }
																	      }
																	  }
																        }
																    }
																}
															        break;
															      }
															    default:;
															    }
														      }
														    break;
													          default:;
													          }
													      }
													  }
												        }
												      if ((_q90 == _q41 && ! TREE_SIDE_EFFECTS (_q90)) || (operand_equal_p (_q90, _q41, 0) && types_match (_q90, _q41)))
													{
													  {
													    tree _q91_pops[1];
													    if (gimple_nop_convert (_q91, _q91_pops, valueize))
													      {
														tree _q110 = _q91_pops[0];
														switch (TREE_CODE (_q110))
														  {
														  case SSA_NAME:
														    if (gimple *_d7 = get_def (valueize, _q110))
														      {
															if (gassign *_a7 = dyn_cast <gassign *> (_d7))
															  switch (gimple_assign_rhs_code (_a7))
															    {
															    case PLUS_EXPR:
															      {
																tree _q120 = gimple_assign_rhs1 (_a7);
																_q120 = do_valueize (valueize, _q120);
																tree _q121 = gimple_assign_rhs2 (_a7);
																_q121 = do_valueize (valueize, _q121);
																if (tree_swap_operands_p (_q120, _q121))
																  std::swap (_q120, _q121);
																{
																  tree _q120_pops[1];
																  if (gimple_nop_convert (_q120, _q120_pops, valueize))
																    {
																      tree _q130 = _q120_pops[0];
																      if ((_q130 == _q41 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q41, 0) && types_match (_q130, _q41)))
																	{
																	  {
																	    tree _q121_pops[1];
																	    if (gimple_nop_convert (_q121, _q121_pops, valueize))
																	      {
																		tree _q150 = _q121_pops[0];
																		if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																		  {
																		    if (integer_zerop (_q81))
																		      {
																			{
																			  tree _p1_pops[1];
																			  if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																			    {
																			      tree _q180 = _p1_pops[0];
																			      if ((_q180 == _q41 && ! TREE_SIDE_EFFECTS (_q180)) || (operand_equal_p (_q180, _q41, 0) && types_match (_q180, _q41)))
																				{
																				  if ((_p2 == _q91 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q91, 0) && types_match (_p2, _q91)))
																				    {
																				      {
																					tree captures[3] ATTRIBUTE_UNUSED = { _q41, _q40, _q91 };
																					if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																					  {
																					    {
																					      res_ops[0] = captures[0];
																					      res_ops[1] = captures[1];
																					      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 74, __FILE__, __LINE__, false);
																					      return true;
																					    }
																					  }
																				      }
																				    }
																			        }
																			    }
																			}
																		      }
																		  }
																	      }
																	  }
																        }
																    }
																}
															        break;
															      }
															    default:;
															    }
														      }
														    break;
													          default:;
													          }
													      }
													  }
												        }
												      break;
												    }
												  default:;
												  }
											    }
											  break;
										        default:;
										        }
										      break;
										    }
										  default:;
										  }
									    }
									  break;
								        default:;
								        }
								    }
							          break;
							        }
							      default:;
							      }
						        }
						      break;
						    default:;
						    }
					          break;
					        }
					      case BIT_NOT_EXPR:
					        {
						  tree _q30 = gimple_assign_rhs1 (_a3);
						  _q30 = do_valueize (valueize, _q30);
						  switch (TREE_CODE (_q30))
						    {
						    case SSA_NAME:
						      if (gimple *_d4 = get_def (valueize, _q30))
						        {
							  if (gassign *_a4 = dyn_cast <gassign *> (_d4))
							    switch (gimple_assign_rhs_code (_a4))
							      {
							      case LT_EXPR:
							        {
								  tree _q40 = gimple_assign_rhs1 (_a4);
								  _q40 = do_valueize (valueize, _q40);
								  tree _q41 = gimple_assign_rhs2 (_a4);
								  _q41 = do_valueize (valueize, _q41);
								  switch (TREE_CODE (_q40))
								    {
								    case SSA_NAME:
								      if (gimple *_d5 = get_def (valueize, _q40))
								        {
									  if (gassign *_a5 = dyn_cast <gassign *> (_d5))
									    switch (gimple_assign_rhs_code (_a5))
									      {
									      case BIT_XOR_EXPR:
									        {
										  tree _q50 = gimple_assign_rhs1 (_a5);
										  _q50 = do_valueize (valueize, _q50);
										  tree _q51 = gimple_assign_rhs2 (_a5);
										  _q51 = do_valueize (valueize, _q51);
										  if (tree_swap_operands_p (_q50, _q51))
										    std::swap (_q50, _q51);
										  if (integer_zerop (_q41))
										    {
										      switch (TREE_CODE (_q21))
										        {
											case SSA_NAME:
											  if (gimple *_d6 = get_def (valueize, _q21))
											    {
											      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
											        switch (gimple_assign_rhs_code (_a6))
												  {
												  case LT_EXPR:
												    {
												      tree _q90 = gimple_assign_rhs1 (_a6);
												      _q90 = do_valueize (valueize, _q90);
												      tree _q91 = gimple_assign_rhs2 (_a6);
												      _q91 = do_valueize (valueize, _q91);
												      switch (TREE_CODE (_q90))
												        {
													case SSA_NAME:
													  if (gimple *_d7 = get_def (valueize, _q90))
													    {
													      if (gassign *_a7 = dyn_cast <gassign *> (_d7))
													        switch (gimple_assign_rhs_code (_a7))
														  {
														  case BIT_XOR_EXPR:
														    {
														      tree _q100 = gimple_assign_rhs1 (_a7);
														      _q100 = do_valueize (valueize, _q100);
														      tree _q101 = gimple_assign_rhs2 (_a7);
														      _q101 = do_valueize (valueize, _q101);
														      if (tree_swap_operands_p (_q100, _q101))
														        std::swap (_q100, _q101);
														      if ((_q100 == _q50 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q50, 0) && types_match (_q100, _q50)))
															{
															  {
															    tree _q101_pops[1];
															    if (gimple_nop_convert (_q101, _q101_pops, valueize))
															      {
																tree _q120 = _q101_pops[0];
																switch (TREE_CODE (_q120))
																  {
																  case SSA_NAME:
																    if (gimple *_d8 = get_def (valueize, _q120))
																      {
																	if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																	  switch (gimple_assign_rhs_code (_a8))
																	    {
																	    case PLUS_EXPR:
																	      {
																		tree _q130 = gimple_assign_rhs1 (_a8);
																		_q130 = do_valueize (valueize, _q130);
																		tree _q131 = gimple_assign_rhs2 (_a8);
																		_q131 = do_valueize (valueize, _q131);
																		if (tree_swap_operands_p (_q130, _q131))
																		  std::swap (_q130, _q131);
																		{
																		  tree _q130_pops[1];
																		  if (gimple_nop_convert (_q130, _q130_pops, valueize))
																		    {
																		      tree _q140 = _q130_pops[0];
																		      if ((_q140 == _q50 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q50, 0) && types_match (_q140, _q50)))
																			{
																			  {
																			    tree _q131_pops[1];
																			    if (gimple_nop_convert (_q131, _q131_pops, valueize))
																			      {
																				tree _q160 = _q131_pops[0];
																				if ((_q160 == _q51 && ! TREE_SIDE_EFFECTS (_q160)) || (operand_equal_p (_q160, _q51, 0) && types_match (_q160, _q51)))
																				  {
																				    if (integer_zerop (_q91))
																				      {
																					{
																					  tree _p1_pops[1];
																					  if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																					    {
																					      tree _q190 = _p1_pops[0];
																					      if ((_q190 == _q50 && ! TREE_SIDE_EFFECTS (_q190)) || (operand_equal_p (_q190, _q50, 0) && types_match (_q190, _q50)))
																						{
																						  if ((_p2 == _q101 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q101, 0) && types_match (_p2, _q101)))
																						    {
																						      {
																							tree captures[3] ATTRIBUTE_UNUSED = { _q50, _q51, _q101 };
																							if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																							  {
																							    {
																							      res_ops[0] = captures[0];
																							      res_ops[1] = captures[1];
																							      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 75, __FILE__, __LINE__, false);
																							      return true;
																							    }
																							  }
																						      }
																						    }
																					        }
																					    }
																					}
																				      }
																				  }
																			      }
																			  }
																		        }
																		    }
																		}
																	        break;
																	      }
																	    default:;
																	    }
																      }
																    break;
															          default:;
															          }
															      }
															  }
														        }
														      if ((_q100 == _q51 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q51, 0) && types_match (_q100, _q51)))
															{
															  {
															    tree _q101_pops[1];
															    if (gimple_nop_convert (_q101, _q101_pops, valueize))
															      {
																tree _q120 = _q101_pops[0];
																switch (TREE_CODE (_q120))
																  {
																  case SSA_NAME:
																    if (gimple *_d8 = get_def (valueize, _q120))
																      {
																	if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																	  switch (gimple_assign_rhs_code (_a8))
																	    {
																	    case PLUS_EXPR:
																	      {
																		tree _q130 = gimple_assign_rhs1 (_a8);
																		_q130 = do_valueize (valueize, _q130);
																		tree _q131 = gimple_assign_rhs2 (_a8);
																		_q131 = do_valueize (valueize, _q131);
																		if (tree_swap_operands_p (_q130, _q131))
																		  std::swap (_q130, _q131);
																		{
																		  tree _q130_pops[1];
																		  if (gimple_nop_convert (_q130, _q130_pops, valueize))
																		    {
																		      tree _q140 = _q130_pops[0];
																		      if ((_q140 == _q51 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q51, 0) && types_match (_q140, _q51)))
																			{
																			  {
																			    tree _q131_pops[1];
																			    if (gimple_nop_convert (_q131, _q131_pops, valueize))
																			      {
																				tree _q160 = _q131_pops[0];
																				if ((_q160 == _q50 && ! TREE_SIDE_EFFECTS (_q160)) || (operand_equal_p (_q160, _q50, 0) && types_match (_q160, _q50)))
																				  {
																				    if (integer_zerop (_q91))
																				      {
																					{
																					  tree _p1_pops[1];
																					  if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																					    {
																					      tree _q190 = _p1_pops[0];
																					      if ((_q190 == _q51 && ! TREE_SIDE_EFFECTS (_q190)) || (operand_equal_p (_q190, _q51, 0) && types_match (_q190, _q51)))
																						{
																						  if ((_p2 == _q101 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q101, 0) && types_match (_p2, _q101)))
																						    {
																						      {
																							tree captures[3] ATTRIBUTE_UNUSED = { _q51, _q50, _q101 };
																							if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																							  {
																							    {
																							      res_ops[0] = captures[0];
																							      res_ops[1] = captures[1];
																							      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 75, __FILE__, __LINE__, false);
																							      return true;
																							    }
																							  }
																						      }
																						    }
																					        }
																					    }
																					}
																				      }
																				  }
																			      }
																			  }
																		        }
																		    }
																		}
																	        break;
																	      }
																	    default:;
																	    }
																      }
																    break;
															          default:;
															          }
															      }
															  }
														        }
														      break;
														    }
														  default:;
														  }
													    }
													  break;
												        default:;
												        }
												      break;
												    }
												  default:;
												  }
											    }
											  break;
										        default:;
										        }
										    }
									          break;
									        }
									      default:;
									      }
								        }
								      break;
								    default:;
								    }
							          break;
							        }
							      default:;
							      }
						        }
						      break;
						    default:;
						    }
					          break;
					        }
					      default:;
					      }
				        }
				      break;
				    default:;
				    }
			          break;
			        }
			      case NE_EXPR:
			        {
				  tree _q20 = gimple_assign_rhs1 (_a2);
				  _q20 = do_valueize (valueize, _q20);
				  tree _q21 = gimple_assign_rhs2 (_a2);
				  _q21 = do_valueize (valueize, _q21);
				  if (tree_swap_operands_p (_q20, _q21))
				    std::swap (_q20, _q21);
				  switch (TREE_CODE (_q20))
				    {
				    case SSA_NAME:
				      if (gimple *_d3 = get_def (valueize, _q20))
				        {
					  if (gassign *_a3 = dyn_cast <gassign *> (_d3))
					    switch (gimple_assign_rhs_code (_a3))
					      {
					      case IMAGPART_EXPR:
					        {
						  tree _q30 = TREE_OPERAND (gimple_assign_rhs1 (_a3), 0);
						  if ((TREE_CODE (_q30) == SSA_NAME
						       || is_gimple_min_invariant (_q30)))
						    {
						      _q30 = do_valueize (valueize, _q30);
						      switch (TREE_CODE (_q30))
						        {
							case SSA_NAME:
							  if (gimple *_d4 = get_def (valueize, _q30))
							    {
							      if (gcall *_c4 = dyn_cast <gcall *> (_d4))
							        switch (gimple_call_combined_fn (_c4))
								  {
								  case CFN_ADD_OVERFLOW:
								    if (gimple_call_num_args (_c4) == 2)
								      {
									tree _q40 = gimple_call_arg (_c4, 0);
									_q40 = do_valueize (valueize, _q40);
									tree _q41 = gimple_call_arg (_c4, 1);
									_q41 = do_valueize (valueize, _q41);
									if (tree_swap_operands_p (_q40, _q41))
									  std::swap (_q40, _q41);
									if (integer_zerop (_q21))
									  {
									    {
									      tree _p1_pops[1];
									      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
									        {
										  tree _q80 = _p1_pops[0];
										  if ((_q80 == _q40 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q40, 0) && types_match (_q80, _q40)))
										    {
										      switch (TREE_CODE (_p2))
										        {
											case SSA_NAME:
											  if (gimple *_d5 = get_def (valueize, _p2))
											    {
											      if (gassign *_a5 = dyn_cast <gassign *> (_d5))
											        switch (gimple_assign_rhs_code (_a5))
												  {
												  case REALPART_EXPR:
												    {
												      tree _q100 = TREE_OPERAND (gimple_assign_rhs1 (_a5), 0);
												      if ((TREE_CODE (_q100) == SSA_NAME
												           || is_gimple_min_invariant (_q100)))
												        {
													  _q100 = do_valueize (valueize, _q100);
													  if ((_q100 == _q30 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q30, 0) && types_match (_q100, _q30)))
													    {
													      {
														tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q41, _q30 };
														if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
														  {
														    {
														      res_ops[0] = captures[0];
														      res_ops[1] = captures[1];
														      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 76, __FILE__, __LINE__, false);
														      return true;
														    }
														  }
													      }
													    }
												        }
												      break;
												    }
												  default:;
												  }
											    }
											  break;
										        default:;
										        }
										    }
										  if ((_q80 == _q41 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q41, 0) && types_match (_q80, _q41)))
										    {
										      switch (TREE_CODE (_p2))
										        {
											case SSA_NAME:
											  if (gimple *_d5 = get_def (valueize, _p2))
											    {
											      if (gassign *_a5 = dyn_cast <gassign *> (_d5))
											        switch (gimple_assign_rhs_code (_a5))
												  {
												  case REALPART_EXPR:
												    {
												      tree _q100 = TREE_OPERAND (gimple_assign_rhs1 (_a5), 0);
												      if ((TREE_CODE (_q100) == SSA_NAME
												           || is_gimple_min_invariant (_q100)))
												        {
													  _q100 = do_valueize (valueize, _q100);
													  if ((_q100 == _q30 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q30, 0) && types_match (_q100, _q30)))
													    {
													      {
														tree captures[3] ATTRIBUTE_UNUSED = { _q41, _q40, _q30 };
														if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
														  {
														    {
														      res_ops[0] = captures[0];
														      res_ops[1] = captures[1];
														      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 76, __FILE__, __LINE__, false);
														      return true;
														    }
														  }
													      }
													    }
												        }
												      break;
												    }
												  default:;
												  }
											    }
											  break;
										        default:;
										        }
										    }
									        }
									    }
									  }
								      }
								    break;
								  default:;
								  }
							    }
							  break;
						        default:;
						        }
						    }
					          break;
					        }
					      default:;
					      }
				        }
				      break;
				    default:;
				    }
			          break;
			        }
			      default:;
			      }
		        }
		      break;
		    case LT_EXPR:
		      {
			tree _q20 = TREE_OPERAND (_p0, 0);
			if ((TREE_CODE (_q20) == SSA_NAME
			     || is_gimple_min_invariant (_q20)))
			  {
			    _q20 = do_valueize (valueize, _q20);
			    tree _q21 = TREE_OPERAND (_p0, 1);
			    if ((TREE_CODE (_q21) == SSA_NAME
			         || is_gimple_min_invariant (_q21)))
			      {
				_q21 = do_valueize (valueize, _q21);
				switch (TREE_CODE (_q20))
				  {
				  case SSA_NAME:
				    if (gimple *_d2 = get_def (valueize, _q20))
				      {
					if (gassign *_a2 = dyn_cast <gassign *> (_d2))
					  switch (gimple_assign_rhs_code (_a2))
					    {
					    case BIT_AND_EXPR:
					      {
						tree _q30 = gimple_assign_rhs1 (_a2);
						_q30 = do_valueize (valueize, _q30);
						tree _q31 = gimple_assign_rhs2 (_a2);
						_q31 = do_valueize (valueize, _q31);
						if (tree_swap_operands_p (_q30, _q31))
						  std::swap (_q30, _q31);
						switch (TREE_CODE (_q30))
						  {
						  case SSA_NAME:
						    if (gimple *_d3 = get_def (valueize, _q30))
						      {
							if (gassign *_a3 = dyn_cast <gassign *> (_d3))
							  switch (gimple_assign_rhs_code (_a3))
							    {
							    case BIT_XOR_EXPR:
							      {
								tree _q40 = gimple_assign_rhs1 (_a3);
								_q40 = do_valueize (valueize, _q40);
								tree _q41 = gimple_assign_rhs2 (_a3);
								_q41 = do_valueize (valueize, _q41);
								if (tree_swap_operands_p (_q40, _q41))
								  std::swap (_q40, _q41);
								{
								  tree _q41_pops[1];
								  if (gimple_nop_convert (_q41, _q41_pops, valueize))
								    {
								      tree _q60 = _q41_pops[0];
								      switch (TREE_CODE (_q60))
								        {
									case SSA_NAME:
									  if (gimple *_d4 = get_def (valueize, _q60))
									    {
									      if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									        switch (gimple_assign_rhs_code (_a4))
										  {
										  case PLUS_EXPR:
										    {
										      tree _q70 = gimple_assign_rhs1 (_a4);
										      _q70 = do_valueize (valueize, _q70);
										      tree _q71 = gimple_assign_rhs2 (_a4);
										      _q71 = do_valueize (valueize, _q71);
										      if (tree_swap_operands_p (_q70, _q71))
										        std::swap (_q70, _q71);
										      {
											tree _q70_pops[1];
											if (gimple_nop_convert (_q70, _q70_pops, valueize))
											  {
											    tree _q80 = _q70_pops[0];
											    if ((_q80 == _q40 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q40, 0) && types_match (_q80, _q40)))
											      {
												{
												  tree _q71_pops[1];
												  if (gimple_nop_convert (_q71, _q71_pops, valueize))
												    {
												      tree _q100 = _q71_pops[0];
												      switch (TREE_CODE (_q31))
												        {
													case SSA_NAME:
													  if (gimple *_d5 = get_def (valueize, _q31))
													    {
													      if (gassign *_a5 = dyn_cast <gassign *> (_d5))
													        switch (gimple_assign_rhs_code (_a5))
														  {
														  case BIT_NOT_EXPR:
														    {
														      tree _q120 = gimple_assign_rhs1 (_a5);
														      _q120 = do_valueize (valueize, _q120);
														      switch (TREE_CODE (_q120))
														        {
															case SSA_NAME:
															  if (gimple *_d6 = get_def (valueize, _q120))
															    {
															      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
															        switch (gimple_assign_rhs_code (_a6))
																  {
																  case BIT_XOR_EXPR:
																    {
																      tree _q130 = gimple_assign_rhs1 (_a6);
																      _q130 = do_valueize (valueize, _q130);
																      tree _q131 = gimple_assign_rhs2 (_a6);
																      _q131 = do_valueize (valueize, _q131);
																      if (tree_swap_operands_p (_q130, _q131))
																        std::swap (_q130, _q131);
																      if ((_q130 == _q40 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q40, 0) && types_match (_q130, _q40)))
																	{
																	  if ((_q131 == _q100 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q100, 0) && types_match (_q131, _q100)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  {
																		    tree _p1_pops[1];
																		    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		      {
																			tree _q170 = _p1_pops[0];
																			if ((_q170 == _q40 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q40, 0) && types_match (_q170, _q40)))
																			  {
																			    if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																			      {
																				{
																				  tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																				  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				    {
																				      {
																					res_ops[0] = captures[0];
																					res_ops[1] = captures[1];
																					if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					return true;
																				      }
																				    }
																				}
																			      }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																      if ((_q130 == _q100 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q100, 0) && types_match (_q130, _q100)))
																	{
																	  if ((_q131 == _q40 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q40, 0) && types_match (_q131, _q40)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  {
																		    tree _p1_pops[1];
																		    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		      {
																			tree _q170 = _p1_pops[0];
																			if ((_q170 == _q40 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q40, 0) && types_match (_q170, _q40)))
																			  {
																			    if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																			      {
																				{
																				  tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																				  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				    {
																				      {
																					res_ops[0] = captures[0];
																					res_ops[1] = captures[1];
																					if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					return true;
																				      }
																				    }
																				}
																			      }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																      break;
																    }
																  default:;
																  }
															    }
															  break;
														        default:;
														        }
														      break;
														    }
														  default:;
														  }
													    }
													  break;
												        default:;
												        }
												    }
												}
											      }
											  }
										      }
										      break;
										    }
										  default:;
										  }
									    }
									  break;
								        default:;
								        }
								    }
								}
								{
								  tree _q40_pops[1];
								  if (gimple_nop_convert (_q40, _q40_pops, valueize))
								    {
								      tree _q50 = _q40_pops[0];
								      switch (TREE_CODE (_q50))
								        {
									case SSA_NAME:
									  if (gimple *_d4 = get_def (valueize, _q50))
									    {
									      if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									        switch (gimple_assign_rhs_code (_a4))
										  {
										  case PLUS_EXPR:
										    {
										      tree _q60 = gimple_assign_rhs1 (_a4);
										      _q60 = do_valueize (valueize, _q60);
										      tree _q61 = gimple_assign_rhs2 (_a4);
										      _q61 = do_valueize (valueize, _q61);
										      if (tree_swap_operands_p (_q60, _q61))
										        std::swap (_q60, _q61);
										      {
											tree _q60_pops[1];
											if (gimple_nop_convert (_q60, _q60_pops, valueize))
											  {
											    tree _q70 = _q60_pops[0];
											    switch (TREE_CODE (_q61))
											      {
											      case INTEGER_CST:
											        {
												  if ((_q41 == _q70 && ! TREE_SIDE_EFFECTS (_q41)) || (operand_equal_p (_q41, _q70, 0) && types_match (_q41, _q70)))
												    {
												      switch (TREE_CODE (_q31))
												        {
													case SSA_NAME:
													  if (gimple *_d5 = get_def (valueize, _q31))
													    {
													      if (gassign *_a5 = dyn_cast <gassign *> (_d5))
													        switch (gimple_assign_rhs_code (_a5))
														  {
														  case BIT_XOR_EXPR:
														    {
														      tree _q110 = gimple_assign_rhs1 (_a5);
														      _q110 = do_valueize (valueize, _q110);
														      tree _q111 = gimple_assign_rhs2 (_a5);
														      _q111 = do_valueize (valueize, _q111);
														      if (tree_swap_operands_p (_q110, _q111))
														        std::swap (_q110, _q111);
														      if ((_q110 == _q70 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q70, 0) && types_match (_q110, _q70)))
															{
															  switch (TREE_CODE (_q111))
															    {
															    case INTEGER_CST:
															      {
																if (integer_zerop (_q21))
																  {
																    {
																      tree _p1_pops[1];
																      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																        {
																	  tree _q150 = _p1_pops[0];
																	  if ((_q150 == _q70 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q70, 0) && types_match (_q150, _q70)))
																	    {
																	      if ((_p2 == _q40 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q40, 0) && types_match (_p2, _q40)))
																		{
																		  {
																		    tree captures[4] ATTRIBUTE_UNUSED = { _q70, _q61, _q40, _q111 };
																		    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																		      {
																			if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			  {
																			    {
																			      res_ops[0] = captures[0];
																			      res_ops[1] = captures[1];
																			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																			      return true;
																			    }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																  }
															        break;
															      }
															    default:;
															    }
														        }
														      switch (TREE_CODE (_q110))
														        {
															case INTEGER_CST:
															  {
															    if ((_q111 == _q70 && ! TREE_SIDE_EFFECTS (_q111)) || (operand_equal_p (_q111, _q70, 0) && types_match (_q111, _q70)))
															      {
																if (integer_zerop (_q21))
																  {
																    {
																      tree _p1_pops[1];
																      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																        {
																	  tree _q150 = _p1_pops[0];
																	  if ((_q150 == _q70 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q70, 0) && types_match (_q150, _q70)))
																	    {
																	      if ((_p2 == _q40 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q40, 0) && types_match (_p2, _q40)))
																		{
																		  {
																		    tree captures[4] ATTRIBUTE_UNUSED = { _q70, _q61, _q40, _q110 };
																		    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																		      {
																			if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			  {
																			    {
																			      res_ops[0] = captures[0];
																			      res_ops[1] = captures[1];
																			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																			      return true;
																			    }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																  }
															      }
															    break;
															  }
														        default:;
														        }
														      break;
														    }
														  default:;
														  }
													    }
													  break;
												        default:;
												        }
												    }
											          break;
											        }
											      default:;
											      }
											  {
											    tree _q61_pops[1];
											    if (gimple_nop_convert (_q61, _q61_pops, valueize))
											      {
												tree _q90 = _q61_pops[0];
												if ((_q41 == _q70 && ! TREE_SIDE_EFFECTS (_q41)) || (operand_equal_p (_q41, _q70, 0) && types_match (_q41, _q70)))
												  {
												    switch (TREE_CODE (_q31))
												      {
												      case SSA_NAME:
												        if (gimple *_d5 = get_def (valueize, _q31))
												          {
													    if (gassign *_a5 = dyn_cast <gassign *> (_d5))
													      switch (gimple_assign_rhs_code (_a5))
														{
														case BIT_NOT_EXPR:
														  {
														    tree _q120 = gimple_assign_rhs1 (_a5);
														    _q120 = do_valueize (valueize, _q120);
														    switch (TREE_CODE (_q120))
														      {
														      case SSA_NAME:
														        if (gimple *_d6 = get_def (valueize, _q120))
														          {
															    if (gassign *_a6 = dyn_cast <gassign *> (_d6))
															      switch (gimple_assign_rhs_code (_a6))
																{
																case BIT_XOR_EXPR:
																  {
																    tree _q130 = gimple_assign_rhs1 (_a6);
																    _q130 = do_valueize (valueize, _q130);
																    tree _q131 = gimple_assign_rhs2 (_a6);
																    _q131 = do_valueize (valueize, _q131);
																    if (tree_swap_operands_p (_q130, _q131))
																      std::swap (_q130, _q131);
																    if ((_q130 == _q70 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q70, 0) && types_match (_q130, _q70)))
																      {
																	if ((_q131 == _q90 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q90, 0) && types_match (_q131, _q90)))
																	  {
																	    if (integer_zerop (_q21))
																	      {
																		{
																		  tree _p1_pops[1];
																		  if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		    {
																		      tree _q170 = _p1_pops[0];
																		      if ((_q170 == _q70 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q70, 0) && types_match (_q170, _q70)))
																			{
																			  if ((_p2 == _q40 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q40, 0) && types_match (_p2, _q40)))
																			    {
																			      {
																				tree captures[3] ATTRIBUTE_UNUSED = { _q70, _q90, _q40 };
																				if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				  {
																				    {
																				      res_ops[0] = captures[0];
																				      res_ops[1] = captures[1];
																				      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																				      return true;
																				    }
																				  }
																			      }
																			    }
																		        }
																		    }
																		}
																	      }
																	  }
																      }
																    if ((_q130 == _q90 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q90, 0) && types_match (_q130, _q90)))
																      {
																	if ((_q131 == _q70 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q70, 0) && types_match (_q131, _q70)))
																	  {
																	    if (integer_zerop (_q21))
																	      {
																		{
																		  tree _p1_pops[1];
																		  if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		    {
																		      tree _q170 = _p1_pops[0];
																		      if ((_q170 == _q70 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q70, 0) && types_match (_q170, _q70)))
																			{
																			  if ((_p2 == _q40 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q40, 0) && types_match (_p2, _q40)))
																			    {
																			      {
																				tree captures[3] ATTRIBUTE_UNUSED = { _q70, _q90, _q40 };
																				if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				  {
																				    {
																				      res_ops[0] = captures[0];
																				      res_ops[1] = captures[1];
																				      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																				      return true;
																				    }
																				  }
																			      }
																			    }
																		        }
																		    }
																		}
																	      }
																	  }
																      }
																    break;
																  }
																default:;
																}
														          }
														        break;
														      default:;
														      }
														    break;
														  }
														default:;
														}
												          }
												        break;
												      default:;
												      }
												  }
											      }
											  }
											  }
										      }
										      break;
										    }
										  default:;
										  }
									    }
									  break;
								        default:;
								        }
								    }
								}
								switch (TREE_CODE (_q41))
								  {
								  case INTEGER_CST:
								    {
								      switch (TREE_CODE (_q31))
								        {
									case SSA_NAME:
									  if (gimple *_d4 = get_def (valueize, _q31))
									    {
									      if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									        switch (gimple_assign_rhs_code (_a4))
										  {
										  case BIT_XOR_EXPR:
										    {
										      tree _q70 = gimple_assign_rhs1 (_a4);
										      _q70 = do_valueize (valueize, _q70);
										      tree _q71 = gimple_assign_rhs2 (_a4);
										      _q71 = do_valueize (valueize, _q71);
										      if (tree_swap_operands_p (_q70, _q71))
										        std::swap (_q70, _q71);
										      if ((_q70 == _q40 && ! TREE_SIDE_EFFECTS (_q70)) || (operand_equal_p (_q70, _q40, 0) && types_match (_q70, _q40)))
											{
											  {
											    tree _q71_pops[1];
											    if (gimple_nop_convert (_q71, _q71_pops, valueize))
											      {
												tree _q90 = _q71_pops[0];
												switch (TREE_CODE (_q90))
												  {
												  case SSA_NAME:
												    if (gimple *_d5 = get_def (valueize, _q90))
												      {
													if (gassign *_a5 = dyn_cast <gassign *> (_d5))
													  switch (gimple_assign_rhs_code (_a5))
													    {
													    case PLUS_EXPR:
													      {
														tree _q100 = gimple_assign_rhs1 (_a5);
														_q100 = do_valueize (valueize, _q100);
														tree _q101 = gimple_assign_rhs2 (_a5);
														_q101 = do_valueize (valueize, _q101);
														if (tree_swap_operands_p (_q100, _q101))
														  std::swap (_q100, _q101);
														{
														  tree _q100_pops[1];
														  if (gimple_nop_convert (_q100, _q100_pops, valueize))
														    {
														      tree _q110 = _q100_pops[0];
														      if ((_q110 == _q40 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q40, 0) && types_match (_q110, _q40)))
															{
															  switch (TREE_CODE (_q101))
															    {
															    case INTEGER_CST:
															      {
																if (integer_zerop (_q21))
																  {
																    {
																      tree _p1_pops[1];
																      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																        {
																	  tree _q150 = _p1_pops[0];
																	  if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																	    {
																	      if ((_p2 == _q71 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q71, 0) && types_match (_p2, _q71)))
																		{
																		  {
																		    tree captures[4] ATTRIBUTE_UNUSED = { _q40, _q101, _q71, _q41 };
																		    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																		      {
																			if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			  {
																			    {
																			      res_ops[0] = captures[0];
																			      res_ops[1] = captures[1];
																			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																			      return true;
																			    }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																  }
															        break;
															      }
															    default:;
															    }
														        }
														    }
														}
													        break;
													      }
													    default:;
													    }
												      }
												    break;
											          default:;
											          }
											      }
											  }
										        }
										      break;
										    }
										  default:;
										  }
									    }
									  break;
								        default:;
								        }
								      break;
								    }
							          default:;
							          }
							      {
								tree _q41_pops[1];
								if (gimple_nop_convert (_q41, _q41_pops, valueize))
								  {
								    tree _q60 = _q41_pops[0];
								    switch (TREE_CODE (_q60))
								      {
								      case SSA_NAME:
								        if (gimple *_d4 = get_def (valueize, _q60))
								          {
									    if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									      switch (gimple_assign_rhs_code (_a4))
										{
										case PLUS_EXPR:
										  {
										    tree _q70 = gimple_assign_rhs1 (_a4);
										    _q70 = do_valueize (valueize, _q70);
										    tree _q71 = gimple_assign_rhs2 (_a4);
										    _q71 = do_valueize (valueize, _q71);
										    if (tree_swap_operands_p (_q70, _q71))
										      std::swap (_q70, _q71);
										    {
										      tree _q70_pops[1];
										      if (gimple_nop_convert (_q70, _q70_pops, valueize))
										        {
											  tree _q80 = _q70_pops[0];
											  if ((_q80 == _q40 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q40, 0) && types_match (_q80, _q40)))
											    {
											      switch (TREE_CODE (_q71))
											        {
												case INTEGER_CST:
												  {
												    switch (TREE_CODE (_q31))
												      {
												      case SSA_NAME:
												        if (gimple *_d5 = get_def (valueize, _q31))
												          {
													    if (gassign *_a5 = dyn_cast <gassign *> (_d5))
													      switch (gimple_assign_rhs_code (_a5))
														{
														case BIT_XOR_EXPR:
														  {
														    tree _q110 = gimple_assign_rhs1 (_a5);
														    _q110 = do_valueize (valueize, _q110);
														    tree _q111 = gimple_assign_rhs2 (_a5);
														    _q111 = do_valueize (valueize, _q111);
														    if (tree_swap_operands_p (_q110, _q111))
														      std::swap (_q110, _q111);
														    if ((_q110 == _q40 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q40, 0) && types_match (_q110, _q40)))
														      {
															switch (TREE_CODE (_q111))
															  {
															  case INTEGER_CST:
															    {
															      if (integer_zerop (_q21))
																{
																  {
																    tree _p1_pops[1];
																    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																      {
																	tree _q150 = _p1_pops[0];
																	if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																	  {
																	    if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																	      {
																		{
																		  tree captures[4] ATTRIBUTE_UNUSED = { _q40, _q71, _q41, _q111 };
																		  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																		    {
																		      if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			{
																			  {
																			    res_ops[0] = captures[0];
																			    res_ops[1] = captures[1];
																			    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																			    return true;
																			  }
																			}
																		    }
																		}
																	      }
																	  }
																      }
																  }
															        }
															      break;
															    }
														          default:;
														          }
														      }
														    switch (TREE_CODE (_q110))
														      {
														      case INTEGER_CST:
														        {
															  if ((_q111 == _q40 && ! TREE_SIDE_EFFECTS (_q111)) || (operand_equal_p (_q111, _q40, 0) && types_match (_q111, _q40)))
															    {
															      if (integer_zerop (_q21))
																{
																  {
																    tree _p1_pops[1];
																    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																      {
																	tree _q150 = _p1_pops[0];
																	if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																	  {
																	    if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																	      {
																		{
																		  tree captures[4] ATTRIBUTE_UNUSED = { _q40, _q71, _q41, _q110 };
																		  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																		    {
																		      if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			{
																			  {
																			    res_ops[0] = captures[0];
																			    res_ops[1] = captures[1];
																			    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																			    return true;
																			  }
																			}
																		    }
																		}
																	      }
																	  }
																      }
																  }
															        }
															    }
														          break;
														        }
														      default:;
														      }
														    break;
														  }
														default:;
														}
												          }
												        break;
												      default:;
												      }
												    break;
												  }
											        default:;
											        }
											    }
										        }
										    }
										    break;
										  }
										default:;
										}
								          }
								        break;
								      default:;
								      }
								  }
							      }
								switch (TREE_CODE (_q40))
								  {
								  case INTEGER_CST:
								    {
								      switch (TREE_CODE (_q31))
								        {
									case SSA_NAME:
									  if (gimple *_d4 = get_def (valueize, _q31))
									    {
									      if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									        switch (gimple_assign_rhs_code (_a4))
										  {
										  case BIT_XOR_EXPR:
										    {
										      tree _q70 = gimple_assign_rhs1 (_a4);
										      _q70 = do_valueize (valueize, _q70);
										      tree _q71 = gimple_assign_rhs2 (_a4);
										      _q71 = do_valueize (valueize, _q71);
										      if (tree_swap_operands_p (_q70, _q71))
										        std::swap (_q70, _q71);
										      if ((_q70 == _q41 && ! TREE_SIDE_EFFECTS (_q70)) || (operand_equal_p (_q70, _q41, 0) && types_match (_q70, _q41)))
											{
											  {
											    tree _q71_pops[1];
											    if (gimple_nop_convert (_q71, _q71_pops, valueize))
											      {
												tree _q90 = _q71_pops[0];
												switch (TREE_CODE (_q90))
												  {
												  case SSA_NAME:
												    if (gimple *_d5 = get_def (valueize, _q90))
												      {
													if (gassign *_a5 = dyn_cast <gassign *> (_d5))
													  switch (gimple_assign_rhs_code (_a5))
													    {
													    case PLUS_EXPR:
													      {
														tree _q100 = gimple_assign_rhs1 (_a5);
														_q100 = do_valueize (valueize, _q100);
														tree _q101 = gimple_assign_rhs2 (_a5);
														_q101 = do_valueize (valueize, _q101);
														if (tree_swap_operands_p (_q100, _q101))
														  std::swap (_q100, _q101);
														{
														  tree _q100_pops[1];
														  if (gimple_nop_convert (_q100, _q100_pops, valueize))
														    {
														      tree _q110 = _q100_pops[0];
														      if ((_q110 == _q41 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q41, 0) && types_match (_q110, _q41)))
															{
															  switch (TREE_CODE (_q101))
															    {
															    case INTEGER_CST:
															      {
																if (integer_zerop (_q21))
																  {
																    {
																      tree _p1_pops[1];
																      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																        {
																	  tree _q150 = _p1_pops[0];
																	  if ((_q150 == _q41 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q41, 0) && types_match (_q150, _q41)))
																	    {
																	      if ((_p2 == _q71 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q71, 0) && types_match (_p2, _q71)))
																		{
																		  {
																		    tree captures[4] ATTRIBUTE_UNUSED = { _q41, _q101, _q71, _q40 };
																		    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																		      {
																			if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			  {
																			    {
																			      res_ops[0] = captures[0];
																			      res_ops[1] = captures[1];
																			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																			      return true;
																			    }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																  }
															        break;
															      }
															    default:;
															    }
														        }
														    }
														}
													        break;
													      }
													    default:;
													    }
												      }
												    break;
											          default:;
											          }
											      }
											  }
										        }
										      {
											tree _q70_pops[1];
											if (gimple_nop_convert (_q70, _q70_pops, valueize))
											  {
											    tree _q80 = _q70_pops[0];
											    switch (TREE_CODE (_q80))
											      {
											      case SSA_NAME:
											        if (gimple *_d5 = get_def (valueize, _q80))
											          {
												    if (gassign *_a5 = dyn_cast <gassign *> (_d5))
												      switch (gimple_assign_rhs_code (_a5))
													{
													case PLUS_EXPR:
													  {
													    tree _q90 = gimple_assign_rhs1 (_a5);
													    _q90 = do_valueize (valueize, _q90);
													    tree _q91 = gimple_assign_rhs2 (_a5);
													    _q91 = do_valueize (valueize, _q91);
													    if (tree_swap_operands_p (_q90, _q91))
													      std::swap (_q90, _q91);
													    {
													      tree _q90_pops[1];
													      if (gimple_nop_convert (_q90, _q90_pops, valueize))
													        {
														  tree _q100 = _q90_pops[0];
														  if ((_q100 == _q41 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q41, 0) && types_match (_q100, _q41)))
														    {
														      switch (TREE_CODE (_q91))
														        {
															case INTEGER_CST:
															  {
															    if ((_q71 == _q41 && ! TREE_SIDE_EFFECTS (_q71)) || (operand_equal_p (_q71, _q41, 0) && types_match (_q71, _q41)))
															      {
																if (integer_zerop (_q21))
																  {
																    {
																      tree _p1_pops[1];
																      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																        {
																	  tree _q150 = _p1_pops[0];
																	  if ((_q150 == _q41 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q41, 0) && types_match (_q150, _q41)))
																	    {
																	      if ((_p2 == _q70 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q70, 0) && types_match (_p2, _q70)))
																		{
																		  {
																		    tree captures[4] ATTRIBUTE_UNUSED = { _q41, _q91, _q70, _q40 };
																		    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																		      {
																			if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			  {
																			    {
																			      res_ops[0] = captures[0];
																			      res_ops[1] = captures[1];
																			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																			      return true;
																			    }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																  }
															      }
															    break;
															  }
														        default:;
														        }
														    }
													        }
													    }
													    break;
													  }
													default:;
													}
											          }
											        break;
											      default:;
											      }
											  }
										      }
										      break;
										    }
										  default:;
										  }
									    }
									  break;
								        default:;
								        }
								      break;
								    }
							          default:;
							          }
								switch (TREE_CODE (_q41))
								  {
								  case INTEGER_CST:
								    {
								      switch (TREE_CODE (_q31))
								        {
									case SSA_NAME:
									  if (gimple *_d4 = get_def (valueize, _q31))
									    {
									      if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									        switch (gimple_assign_rhs_code (_a4))
										  {
										  case BIT_XOR_EXPR:
										    {
										      tree _q70 = gimple_assign_rhs1 (_a4);
										      _q70 = do_valueize (valueize, _q70);
										      tree _q71 = gimple_assign_rhs2 (_a4);
										      _q71 = do_valueize (valueize, _q71);
										      if (tree_swap_operands_p (_q70, _q71))
										        std::swap (_q70, _q71);
										      {
											tree _q70_pops[1];
											if (gimple_nop_convert (_q70, _q70_pops, valueize))
											  {
											    tree _q80 = _q70_pops[0];
											    switch (TREE_CODE (_q80))
											      {
											      case SSA_NAME:
											        if (gimple *_d5 = get_def (valueize, _q80))
											          {
												    if (gassign *_a5 = dyn_cast <gassign *> (_d5))
												      switch (gimple_assign_rhs_code (_a5))
													{
													case PLUS_EXPR:
													  {
													    tree _q90 = gimple_assign_rhs1 (_a5);
													    _q90 = do_valueize (valueize, _q90);
													    tree _q91 = gimple_assign_rhs2 (_a5);
													    _q91 = do_valueize (valueize, _q91);
													    if (tree_swap_operands_p (_q90, _q91))
													      std::swap (_q90, _q91);
													    {
													      tree _q90_pops[1];
													      if (gimple_nop_convert (_q90, _q90_pops, valueize))
													        {
														  tree _q100 = _q90_pops[0];
														  if ((_q100 == _q40 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q40, 0) && types_match (_q100, _q40)))
														    {
														      switch (TREE_CODE (_q91))
														        {
															case INTEGER_CST:
															  {
															    if ((_q71 == _q40 && ! TREE_SIDE_EFFECTS (_q71)) || (operand_equal_p (_q71, _q40, 0) && types_match (_q71, _q40)))
															      {
																if (integer_zerop (_q21))
																  {
																    {
																      tree _p1_pops[1];
																      if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																        {
																	  tree _q150 = _p1_pops[0];
																	  if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																	    {
																	      if ((_p2 == _q70 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q70, 0) && types_match (_p2, _q70)))
																		{
																		  {
																		    tree captures[4] ATTRIBUTE_UNUSED = { _q40, _q91, _q70, _q41 };
																		    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																		      {
																			if (wi::bit_and (wi::to_wide (captures[1]), wi::to_wide (captures[3])) == 0
)
																			  {
																			    {
																			      res_ops[0] = captures[0];
																			      res_ops[1] = captures[1];
																			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 72, __FILE__, __LINE__, false);
																			      return true;
																			    }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																  }
															      }
															    break;
															  }
														        default:;
														        }
														    }
													        }
													    }
													    break;
													  }
													default:;
													}
											          }
											        break;
											      default:;
											      }
											  }
										      }
										      break;
										    }
										  default:;
										  }
									    }
									  break;
								        default:;
								        }
								      break;
								    }
							          default:;
							          }
							        break;
							      }
							    case BIT_NOT_EXPR:
							      {
								tree _q40 = gimple_assign_rhs1 (_a3);
								_q40 = do_valueize (valueize, _q40);
								switch (TREE_CODE (_q40))
								  {
								  case SSA_NAME:
								    if (gimple *_d4 = get_def (valueize, _q40))
								      {
									if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									  switch (gimple_assign_rhs_code (_a4))
									    {
									    case BIT_XOR_EXPR:
									      {
										tree _q50 = gimple_assign_rhs1 (_a4);
										_q50 = do_valueize (valueize, _q50);
										tree _q51 = gimple_assign_rhs2 (_a4);
										_q51 = do_valueize (valueize, _q51);
										if (tree_swap_operands_p (_q50, _q51))
										  std::swap (_q50, _q51);
										switch (TREE_CODE (_q31))
										  {
										  case SSA_NAME:
										    if (gimple *_d5 = get_def (valueize, _q31))
										      {
											if (gassign *_a5 = dyn_cast <gassign *> (_d5))
											  switch (gimple_assign_rhs_code (_a5))
											    {
											    case BIT_XOR_EXPR:
											      {
												tree _q80 = gimple_assign_rhs1 (_a5);
												_q80 = do_valueize (valueize, _q80);
												tree _q81 = gimple_assign_rhs2 (_a5);
												_q81 = do_valueize (valueize, _q81);
												if (tree_swap_operands_p (_q80, _q81))
												  std::swap (_q80, _q81);
												if ((_q80 == _q50 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q50, 0) && types_match (_q80, _q50)))
												  {
												    {
												      tree _q81_pops[1];
												      if (gimple_nop_convert (_q81, _q81_pops, valueize))
												        {
													  tree _q100 = _q81_pops[0];
													  switch (TREE_CODE (_q100))
													    {
													    case SSA_NAME:
													      if (gimple *_d6 = get_def (valueize, _q100))
													        {
														  if (gassign *_a6 = dyn_cast <gassign *> (_d6))
														    switch (gimple_assign_rhs_code (_a6))
														      {
														      case PLUS_EXPR:
														        {
															  tree _q110 = gimple_assign_rhs1 (_a6);
															  _q110 = do_valueize (valueize, _q110);
															  tree _q111 = gimple_assign_rhs2 (_a6);
															  _q111 = do_valueize (valueize, _q111);
															  if (tree_swap_operands_p (_q110, _q111))
															    std::swap (_q110, _q111);
															  {
															    tree _q110_pops[1];
															    if (gimple_nop_convert (_q110, _q110_pops, valueize))
															      {
																tree _q120 = _q110_pops[0];
																if ((_q120 == _q50 && ! TREE_SIDE_EFFECTS (_q120)) || (operand_equal_p (_q120, _q50, 0) && types_match (_q120, _q50)))
																  {
																    {
																      tree _q111_pops[1];
																      if (gimple_nop_convert (_q111, _q111_pops, valueize))
																        {
																	  tree _q140 = _q111_pops[0];
																	  if ((_q140 == _q51 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q51, 0) && types_match (_q140, _q51)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  {
																		    tree _p1_pops[1];
																		    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		      {
																			tree _q170 = _p1_pops[0];
																			if ((_q170 == _q50 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q50, 0) && types_match (_q170, _q50)))
																			  {
																			    if ((_p2 == _q81 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q81, 0) && types_match (_p2, _q81)))
																			      {
																				{
																				  tree captures[3] ATTRIBUTE_UNUSED = { _q50, _q51, _q81 };
																				  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				    {
																				      {
																					res_ops[0] = captures[0];
																					res_ops[1] = captures[1];
																					if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					return true;
																				      }
																				    }
																				}
																			      }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																  }
															      }
															  }
														          break;
														        }
														      default:;
														      }
													        }
													      break;
													    default:;
													    }
												        }
												    }
												  }
												if ((_q80 == _q51 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q51, 0) && types_match (_q80, _q51)))
												  {
												    {
												      tree _q81_pops[1];
												      if (gimple_nop_convert (_q81, _q81_pops, valueize))
												        {
													  tree _q100 = _q81_pops[0];
													  switch (TREE_CODE (_q100))
													    {
													    case SSA_NAME:
													      if (gimple *_d6 = get_def (valueize, _q100))
													        {
														  if (gassign *_a6 = dyn_cast <gassign *> (_d6))
														    switch (gimple_assign_rhs_code (_a6))
														      {
														      case PLUS_EXPR:
														        {
															  tree _q110 = gimple_assign_rhs1 (_a6);
															  _q110 = do_valueize (valueize, _q110);
															  tree _q111 = gimple_assign_rhs2 (_a6);
															  _q111 = do_valueize (valueize, _q111);
															  if (tree_swap_operands_p (_q110, _q111))
															    std::swap (_q110, _q111);
															  {
															    tree _q110_pops[1];
															    if (gimple_nop_convert (_q110, _q110_pops, valueize))
															      {
																tree _q120 = _q110_pops[0];
																if ((_q120 == _q51 && ! TREE_SIDE_EFFECTS (_q120)) || (operand_equal_p (_q120, _q51, 0) && types_match (_q120, _q51)))
																  {
																    {
																      tree _q111_pops[1];
																      if (gimple_nop_convert (_q111, _q111_pops, valueize))
																        {
																	  tree _q140 = _q111_pops[0];
																	  if ((_q140 == _q50 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q50, 0) && types_match (_q140, _q50)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  {
																		    tree _p1_pops[1];
																		    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		      {
																			tree _q170 = _p1_pops[0];
																			if ((_q170 == _q51 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q51, 0) && types_match (_q170, _q51)))
																			  {
																			    if ((_p2 == _q81 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q81, 0) && types_match (_p2, _q81)))
																			      {
																				{
																				  tree captures[3] ATTRIBUTE_UNUSED = { _q51, _q50, _q81 };
																				  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				    {
																				      {
																					res_ops[0] = captures[0];
																					res_ops[1] = captures[1];
																					if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					return true;
																				      }
																				    }
																				}
																			      }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																  }
															      }
															  }
														          break;
														        }
														      default:;
														      }
													        }
													      break;
													    default:;
													    }
												        }
												    }
												  }
												{
												  tree _q80_pops[1];
												  if (gimple_nop_convert (_q80, _q80_pops, valueize))
												    {
												      tree _q90 = _q80_pops[0];
												      switch (TREE_CODE (_q90))
												        {
													case SSA_NAME:
													  if (gimple *_d6 = get_def (valueize, _q90))
													    {
													      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
													        switch (gimple_assign_rhs_code (_a6))
														  {
														  case PLUS_EXPR:
														    {
														      tree _q100 = gimple_assign_rhs1 (_a6);
														      _q100 = do_valueize (valueize, _q100);
														      tree _q101 = gimple_assign_rhs2 (_a6);
														      _q101 = do_valueize (valueize, _q101);
														      if (tree_swap_operands_p (_q100, _q101))
														        std::swap (_q100, _q101);
														      {
															tree _q100_pops[1];
															if (gimple_nop_convert (_q100, _q100_pops, valueize))
															  {
															    tree _q110 = _q100_pops[0];
															    if ((_q110 == _q50 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q50, 0) && types_match (_q110, _q50)))
															      {
																{
																  tree _q101_pops[1];
																  if (gimple_nop_convert (_q101, _q101_pops, valueize))
																    {
																      tree _q130 = _q101_pops[0];
																      if ((_q130 == _q51 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q51, 0) && types_match (_q130, _q51)))
																	{
																	  if ((_q81 == _q50 && ! TREE_SIDE_EFFECTS (_q81)) || (operand_equal_p (_q81, _q50, 0) && types_match (_q81, _q50)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  {
																		    tree _p1_pops[1];
																		    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		      {
																			tree _q170 = _p1_pops[0];
																			if ((_q170 == _q50 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q50, 0) && types_match (_q170, _q50)))
																			  {
																			    if ((_p2 == _q80 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q80, 0) && types_match (_p2, _q80)))
																			      {
																				{
																				  tree captures[3] ATTRIBUTE_UNUSED = { _q50, _q51, _q80 };
																				  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				    {
																				      {
																					res_ops[0] = captures[0];
																					res_ops[1] = captures[1];
																					if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					return true;
																				      }
																				    }
																				}
																			      }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																}
															      }
															    if ((_q110 == _q51 && ! TREE_SIDE_EFFECTS (_q110)) || (operand_equal_p (_q110, _q51, 0) && types_match (_q110, _q51)))
															      {
																{
																  tree _q101_pops[1];
																  if (gimple_nop_convert (_q101, _q101_pops, valueize))
																    {
																      tree _q130 = _q101_pops[0];
																      if ((_q130 == _q50 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q50, 0) && types_match (_q130, _q50)))
																	{
																	  if ((_q81 == _q51 && ! TREE_SIDE_EFFECTS (_q81)) || (operand_equal_p (_q81, _q51, 0) && types_match (_q81, _q51)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  {
																		    tree _p1_pops[1];
																		    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																		      {
																			tree _q170 = _p1_pops[0];
																			if ((_q170 == _q51 && ! TREE_SIDE_EFFECTS (_q170)) || (operand_equal_p (_q170, _q51, 0) && types_match (_q170, _q51)))
																			  {
																			    if ((_p2 == _q80 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q80, 0) && types_match (_p2, _q80)))
																			      {
																				{
																				  tree captures[3] ATTRIBUTE_UNUSED = { _q51, _q50, _q80 };
																				  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																				    {
																				      {
																					res_ops[0] = captures[0];
																					res_ops[1] = captures[1];
																					if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 71, __FILE__, __LINE__, false);
																					return true;
																				      }
																				    }
																				}
																			      }
																			  }
																		      }
																		  }
																	        }
																	    }
																        }
																    }
																}
															      }
															  }
														      }
														      break;
														    }
														  default:;
														  }
													    }
													  break;
												        default:;
												        }
												    }
												}
											        break;
											      }
											    default:;
											    }
										      }
										    break;
									          default:;
									          }
									        break;
									      }
									    default:;
									    }
								      }
								    break;
							          default:;
							          }
							        break;
							      }
							    default:;
							    }
						      }
						    break;
					          default:;
					          }
					        break;
					      }
					    default:;
					    }
				      }
				    break;
			          default:;
			          }
			      }
			  }
		        break;
		      }
		    case GE_EXPR:
		      {
			tree _q20 = TREE_OPERAND (_p0, 0);
			if ((TREE_CODE (_q20) == SSA_NAME
			     || is_gimple_min_invariant (_q20)))
			  {
			    _q20 = do_valueize (valueize, _q20);
			    tree _q21 = TREE_OPERAND (_p0, 1);
			    if ((TREE_CODE (_q21) == SSA_NAME
			         || is_gimple_min_invariant (_q21)))
			      {
				_q21 = do_valueize (valueize, _q21);
				switch (TREE_CODE (_q20))
				  {
				  case SSA_NAME:
				    if (gimple *_d2 = get_def (valueize, _q20))
				      {
					if (gassign *_a2 = dyn_cast <gassign *> (_d2))
					  switch (gimple_assign_rhs_code (_a2))
					    {
					    case BIT_AND_EXPR:
					      {
						tree _q30 = gimple_assign_rhs1 (_a2);
						_q30 = do_valueize (valueize, _q30);
						tree _q31 = gimple_assign_rhs2 (_a2);
						_q31 = do_valueize (valueize, _q31);
						if (tree_swap_operands_p (_q30, _q31))
						  std::swap (_q30, _q31);
						switch (TREE_CODE (_q30))
						  {
						  case SSA_NAME:
						    if (gimple *_d3 = get_def (valueize, _q30))
						      {
							if (gassign *_a3 = dyn_cast <gassign *> (_d3))
							  switch (gimple_assign_rhs_code (_a3))
							    {
							    case BIT_XOR_EXPR:
							      {
								tree _q40 = gimple_assign_rhs1 (_a3);
								_q40 = do_valueize (valueize, _q40);
								tree _q41 = gimple_assign_rhs2 (_a3);
								_q41 = do_valueize (valueize, _q41);
								if (tree_swap_operands_p (_q40, _q41))
								  std::swap (_q40, _q41);
								{
								  tree _q41_pops[1];
								  if (gimple_nop_convert (_q41, _q41_pops, valueize))
								    {
								      tree _q60 = _q41_pops[0];
								      switch (TREE_CODE (_q60))
								        {
									case SSA_NAME:
									  if (gimple *_d4 = get_def (valueize, _q60))
									    {
									      if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									        switch (gimple_assign_rhs_code (_a4))
										  {
										  case PLUS_EXPR:
										    {
										      tree _q70 = gimple_assign_rhs1 (_a4);
										      _q70 = do_valueize (valueize, _q70);
										      tree _q71 = gimple_assign_rhs2 (_a4);
										      _q71 = do_valueize (valueize, _q71);
										      if (tree_swap_operands_p (_q70, _q71))
										        std::swap (_q70, _q71);
										      {
											tree _q70_pops[1];
											if (gimple_nop_convert (_q70, _q70_pops, valueize))
											  {
											    tree _q80 = _q70_pops[0];
											    if ((_q80 == _q40 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q40, 0) && types_match (_q80, _q40)))
											      {
												{
												  tree _q71_pops[1];
												  if (gimple_nop_convert (_q71, _q71_pops, valueize))
												    {
												      tree _q100 = _q71_pops[0];
												      switch (TREE_CODE (_q31))
												        {
													case SSA_NAME:
													  if (gimple *_d5 = get_def (valueize, _q31))
													    {
													      if (gassign *_a5 = dyn_cast <gassign *> (_d5))
													        switch (gimple_assign_rhs_code (_a5))
														  {
														  case BIT_NOT_EXPR:
														    {
														      tree _q120 = gimple_assign_rhs1 (_a5);
														      _q120 = do_valueize (valueize, _q120);
														      switch (TREE_CODE (_q120))
														        {
															case SSA_NAME:
															  if (gimple *_d6 = get_def (valueize, _q120))
															    {
															      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
															        switch (gimple_assign_rhs_code (_a6))
																  {
																  case BIT_XOR_EXPR:
																    {
																      tree _q130 = gimple_assign_rhs1 (_a6);
																      _q130 = do_valueize (valueize, _q130);
																      tree _q131 = gimple_assign_rhs2 (_a6);
																      _q131 = do_valueize (valueize, _q131);
																      if (tree_swap_operands_p (_q130, _q131))
																        std::swap (_q130, _q131);
																      if ((_q130 == _q40 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q40, 0) && types_match (_q130, _q40)))
																	{
																	  if ((_q131 == _q100 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q100, 0) && types_match (_q131, _q100)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  if ((_p1 == _q41 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q41, 0) && types_match (_p1, _q41)))
																		    {
																		      switch (TREE_CODE (_p2))
																		        {
																			case SSA_NAME:
																			  if (gimple *_d7 = get_def (valueize, _p2))
																			    {
																			      if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																			        switch (gimple_assign_rhs_code (_a7))
																				  {
																				  case BIT_XOR_EXPR:
																				    {
																				      tree _q180 = gimple_assign_rhs1 (_a7);
																				      _q180 = do_valueize (valueize, _q180);
																				      tree _q181 = gimple_assign_rhs2 (_a7);
																				      _q181 = do_valueize (valueize, _q181);
																				      if (tree_swap_operands_p (_q180, _q181))
																				        std::swap (_q180, _q181);
																				      switch (TREE_CODE (_q180))
																				        {
																					case SSA_NAME:
																					  if (gimple *_d8 = get_def (valueize, _q180))
																					    {
																					      if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																					        switch (gimple_assign_rhs_code (_a8))
																						  {
																						  case NEGATE_EXPR:
																						    {
																						      tree _q190 = gimple_assign_rhs1 (_a8);
																						      _q190 = do_valueize (valueize, _q190);
																						      switch (TREE_CODE (_q190))
																						        {
																							case SSA_NAME:
																							  if (gimple *_d9 = get_def (valueize, _q190))
																							    {
																							      if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																							        switch (gimple_assign_rhs_code (_a9))
																								  {
																								  CASE_CONVERT:
																								    {
																								      tree _q200 = gimple_assign_rhs1 (_a9);
																								      _q200 = do_valueize (valueize, _q200);
																								      switch (TREE_CODE (_q200))
																								        {
																									case SSA_NAME:
																									  if (gimple *_d10 = get_def (valueize, _q200))
																									    {
																									      if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																									        switch (gimple_assign_rhs_code (_a10))
																										  {
																										  case LT_EXPR:
																										    {
																										      tree _q210 = gimple_assign_rhs1 (_a10);
																										      _q210 = do_valueize (valueize, _q210);
																										      tree _q211 = gimple_assign_rhs2 (_a10);
																										      _q211 = do_valueize (valueize, _q211);
																										      if ((_q210 == _q40 && ! TREE_SIDE_EFFECTS (_q210)) || (operand_equal_p (_q210, _q40, 0) && types_match (_q210, _q40)))
																											{
																											  if (integer_zerop (_q211))
																											    {
																											      if (gimple_max_value (_q181, valueize))
																												{
																												  {
																												    tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																												    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												      {
																													{
																													  res_ops[0] = captures[0];
																													  res_ops[1] = captures[1];
																													  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													  return true;
																													}
																												      }
																												  }
																											        }
																											    }
																										        }
																										      break;
																										    }
																										  default:;
																										  }
																									    }
																									  break;
																								        default:;
																								        }
																								      break;
																								    }
																								  default:;
																								  }
																							    }
																							  break;
																						        default:;
																						        }
																						      break;
																						    }
																						  default:;
																						  }
																					    }
																					  break;
																				        default:;
																				        }
																				    if (gimple_max_value (_q180, valueize))
																				      {
																					switch (TREE_CODE (_q181))
																					  {
																					  case SSA_NAME:
																					    if (gimple *_d8 = get_def (valueize, _q181))
																					      {
																						if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																						  switch (gimple_assign_rhs_code (_a8))
																						    {
																						    case NEGATE_EXPR:
																						      {
																							tree _q200 = gimple_assign_rhs1 (_a8);
																							_q200 = do_valueize (valueize, _q200);
																							switch (TREE_CODE (_q200))
																							  {
																							  case SSA_NAME:
																							    if (gimple *_d9 = get_def (valueize, _q200))
																							      {
																								if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																								  switch (gimple_assign_rhs_code (_a9))
																								    {
																								    CASE_CONVERT:
																								      {
																									tree _q210 = gimple_assign_rhs1 (_a9);
																									_q210 = do_valueize (valueize, _q210);
																									switch (TREE_CODE (_q210))
																									  {
																									  case SSA_NAME:
																									    if (gimple *_d10 = get_def (valueize, _q210))
																									      {
																										if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																										  switch (gimple_assign_rhs_code (_a10))
																										    {
																										    case LT_EXPR:
																										      {
																											tree _q220 = gimple_assign_rhs1 (_a10);
																											_q220 = do_valueize (valueize, _q220);
																											tree _q221 = gimple_assign_rhs2 (_a10);
																											_q221 = do_valueize (valueize, _q221);
																											if ((_q220 == _q40 && ! TREE_SIDE_EFFECTS (_q220)) || (operand_equal_p (_q220, _q40, 0) && types_match (_q220, _q40)))
																											  {
																											    if (integer_zerop (_q221))
																											      {
																												{
																												  tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																												  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												    {
																												      {
																													res_ops[0] = captures[0];
																													res_ops[1] = captures[1];
																													if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													return true;
																												      }
																												    }
																												}
																											      }
																											  }
																										        break;
																										      }
																										    default:;
																										    }
																									      }
																									    break;
																								          default:;
																								          }
																								        break;
																								      }
																								    default:;
																								    }
																							      }
																							    break;
																						          default:;
																						          }
																						        break;
																						      }
																						    default:;
																						    }
																					      }
																					    break;
																				          default:;
																				          }
																				      }
																				      break;
																				    }
																				  default:;
																				  }
																			    }
																			  break;
																		        default:;
																		        }
																		    }
																	        }
																	    }
																        }
																      if ((_q130 == _q100 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q100, 0) && types_match (_q130, _q100)))
																	{
																	  if ((_q131 == _q40 && ! TREE_SIDE_EFFECTS (_q131)) || (operand_equal_p (_q131, _q40, 0) && types_match (_q131, _q40)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  if ((_p1 == _q41 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q41, 0) && types_match (_p1, _q41)))
																		    {
																		      switch (TREE_CODE (_p2))
																		        {
																			case SSA_NAME:
																			  if (gimple *_d7 = get_def (valueize, _p2))
																			    {
																			      if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																			        switch (gimple_assign_rhs_code (_a7))
																				  {
																				  case BIT_XOR_EXPR:
																				    {
																				      tree _q180 = gimple_assign_rhs1 (_a7);
																				      _q180 = do_valueize (valueize, _q180);
																				      tree _q181 = gimple_assign_rhs2 (_a7);
																				      _q181 = do_valueize (valueize, _q181);
																				      if (tree_swap_operands_p (_q180, _q181))
																				        std::swap (_q180, _q181);
																				      switch (TREE_CODE (_q180))
																				        {
																					case SSA_NAME:
																					  if (gimple *_d8 = get_def (valueize, _q180))
																					    {
																					      if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																					        switch (gimple_assign_rhs_code (_a8))
																						  {
																						  case NEGATE_EXPR:
																						    {
																						      tree _q190 = gimple_assign_rhs1 (_a8);
																						      _q190 = do_valueize (valueize, _q190);
																						      switch (TREE_CODE (_q190))
																						        {
																							case SSA_NAME:
																							  if (gimple *_d9 = get_def (valueize, _q190))
																							    {
																							      if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																							        switch (gimple_assign_rhs_code (_a9))
																								  {
																								  CASE_CONVERT:
																								    {
																								      tree _q200 = gimple_assign_rhs1 (_a9);
																								      _q200 = do_valueize (valueize, _q200);
																								      switch (TREE_CODE (_q200))
																								        {
																									case SSA_NAME:
																									  if (gimple *_d10 = get_def (valueize, _q200))
																									    {
																									      if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																									        switch (gimple_assign_rhs_code (_a10))
																										  {
																										  case LT_EXPR:
																										    {
																										      tree _q210 = gimple_assign_rhs1 (_a10);
																										      _q210 = do_valueize (valueize, _q210);
																										      tree _q211 = gimple_assign_rhs2 (_a10);
																										      _q211 = do_valueize (valueize, _q211);
																										      if ((_q210 == _q40 && ! TREE_SIDE_EFFECTS (_q210)) || (operand_equal_p (_q210, _q40, 0) && types_match (_q210, _q40)))
																											{
																											  if (integer_zerop (_q211))
																											    {
																											      if (gimple_max_value (_q181, valueize))
																												{
																												  {
																												    tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																												    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												      {
																													{
																													  res_ops[0] = captures[0];
																													  res_ops[1] = captures[1];
																													  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													  return true;
																													}
																												      }
																												  }
																											        }
																											    }
																										        }
																										      break;
																										    }
																										  default:;
																										  }
																									    }
																									  break;
																								        default:;
																								        }
																								      break;
																								    }
																								  default:;
																								  }
																							    }
																							  break;
																						        default:;
																						        }
																						      break;
																						    }
																						  default:;
																						  }
																					    }
																					  break;
																				        default:;
																				        }
																				    if (gimple_max_value (_q180, valueize))
																				      {
																					switch (TREE_CODE (_q181))
																					  {
																					  case SSA_NAME:
																					    if (gimple *_d8 = get_def (valueize, _q181))
																					      {
																						if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																						  switch (gimple_assign_rhs_code (_a8))
																						    {
																						    case NEGATE_EXPR:
																						      {
																							tree _q200 = gimple_assign_rhs1 (_a8);
																							_q200 = do_valueize (valueize, _q200);
																							switch (TREE_CODE (_q200))
																							  {
																							  case SSA_NAME:
																							    if (gimple *_d9 = get_def (valueize, _q200))
																							      {
																								if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																								  switch (gimple_assign_rhs_code (_a9))
																								    {
																								    CASE_CONVERT:
																								      {
																									tree _q210 = gimple_assign_rhs1 (_a9);
																									_q210 = do_valueize (valueize, _q210);
																									switch (TREE_CODE (_q210))
																									  {
																									  case SSA_NAME:
																									    if (gimple *_d10 = get_def (valueize, _q210))
																									      {
																										if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																										  switch (gimple_assign_rhs_code (_a10))
																										    {
																										    case LT_EXPR:
																										      {
																											tree _q220 = gimple_assign_rhs1 (_a10);
																											_q220 = do_valueize (valueize, _q220);
																											tree _q221 = gimple_assign_rhs2 (_a10);
																											_q221 = do_valueize (valueize, _q221);
																											if ((_q220 == _q40 && ! TREE_SIDE_EFFECTS (_q220)) || (operand_equal_p (_q220, _q40, 0) && types_match (_q220, _q40)))
																											  {
																											    if (integer_zerop (_q221))
																											      {
																												{
																												  tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																												  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												    {
																												      {
																													res_ops[0] = captures[0];
																													res_ops[1] = captures[1];
																													if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													return true;
																												      }
																												    }
																												}
																											      }
																											  }
																										        break;
																										      }
																										    default:;
																										    }
																									      }
																									    break;
																								          default:;
																								          }
																								        break;
																								      }
																								    default:;
																								    }
																							      }
																							    break;
																						          default:;
																						          }
																						        break;
																						      }
																						    default:;
																						    }
																					      }
																					    break;
																				          default:;
																				          }
																				      }
																				      break;
																				    }
																				  default:;
																				  }
																			    }
																			  break;
																		        default:;
																		        }
																		    }
																	        }
																	    }
																        }
																      break;
																    }
																  default:;
																  }
															    }
															  break;
														        default:;
														        }
														      break;
														    }
														  default:;
														  }
													    }
													  break;
												        default:;
												        }
												    }
												}
											      }
											  }
										      }
										      break;
										    }
										  default:;
										  }
									    }
									  break;
								        default:;
								        }
								    }
								}
							        break;
							      }
							    case BIT_NOT_EXPR:
							      {
								tree _q40 = gimple_assign_rhs1 (_a3);
								_q40 = do_valueize (valueize, _q40);
								switch (TREE_CODE (_q40))
								  {
								  case SSA_NAME:
								    if (gimple *_d4 = get_def (valueize, _q40))
								      {
									if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									  switch (gimple_assign_rhs_code (_a4))
									    {
									    case BIT_XOR_EXPR:
									      {
										tree _q50 = gimple_assign_rhs1 (_a4);
										_q50 = do_valueize (valueize, _q50);
										tree _q51 = gimple_assign_rhs2 (_a4);
										_q51 = do_valueize (valueize, _q51);
										if (tree_swap_operands_p (_q50, _q51))
										  std::swap (_q50, _q51);
										switch (TREE_CODE (_q31))
										  {
										  case SSA_NAME:
										    if (gimple *_d5 = get_def (valueize, _q31))
										      {
											if (gassign *_a5 = dyn_cast <gassign *> (_d5))
											  switch (gimple_assign_rhs_code (_a5))
											    {
											    case BIT_XOR_EXPR:
											      {
												tree _q80 = gimple_assign_rhs1 (_a5);
												_q80 = do_valueize (valueize, _q80);
												tree _q81 = gimple_assign_rhs2 (_a5);
												_q81 = do_valueize (valueize, _q81);
												if (tree_swap_operands_p (_q80, _q81))
												  std::swap (_q80, _q81);
												if ((_q80 == _q50 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q50, 0) && types_match (_q80, _q50)))
												  {
												    {
												      tree _q81_pops[1];
												      if (gimple_nop_convert (_q81, _q81_pops, valueize))
												        {
													  tree _q100 = _q81_pops[0];
													  switch (TREE_CODE (_q100))
													    {
													    case SSA_NAME:
													      if (gimple *_d6 = get_def (valueize, _q100))
													        {
														  if (gassign *_a6 = dyn_cast <gassign *> (_d6))
														    switch (gimple_assign_rhs_code (_a6))
														      {
														      case PLUS_EXPR:
														        {
															  tree _q110 = gimple_assign_rhs1 (_a6);
															  _q110 = do_valueize (valueize, _q110);
															  tree _q111 = gimple_assign_rhs2 (_a6);
															  _q111 = do_valueize (valueize, _q111);
															  if (tree_swap_operands_p (_q110, _q111))
															    std::swap (_q110, _q111);
															  {
															    tree _q110_pops[1];
															    if (gimple_nop_convert (_q110, _q110_pops, valueize))
															      {
																tree _q120 = _q110_pops[0];
																if ((_q120 == _q50 && ! TREE_SIDE_EFFECTS (_q120)) || (operand_equal_p (_q120, _q50, 0) && types_match (_q120, _q50)))
																  {
																    {
																      tree _q111_pops[1];
																      if (gimple_nop_convert (_q111, _q111_pops, valueize))
																        {
																	  tree _q140 = _q111_pops[0];
																	  if ((_q140 == _q51 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q51, 0) && types_match (_q140, _q51)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  if ((_p1 == _q81 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q81, 0) && types_match (_p1, _q81)))
																		    {
																		      switch (TREE_CODE (_p2))
																		        {
																			case SSA_NAME:
																			  if (gimple *_d7 = get_def (valueize, _p2))
																			    {
																			      if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																			        switch (gimple_assign_rhs_code (_a7))
																				  {
																				  case BIT_XOR_EXPR:
																				    {
																				      tree _q180 = gimple_assign_rhs1 (_a7);
																				      _q180 = do_valueize (valueize, _q180);
																				      tree _q181 = gimple_assign_rhs2 (_a7);
																				      _q181 = do_valueize (valueize, _q181);
																				      if (tree_swap_operands_p (_q180, _q181))
																				        std::swap (_q180, _q181);
																				      switch (TREE_CODE (_q180))
																				        {
																					case SSA_NAME:
																					  if (gimple *_d8 = get_def (valueize, _q180))
																					    {
																					      if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																					        switch (gimple_assign_rhs_code (_a8))
																						  {
																						  case NEGATE_EXPR:
																						    {
																						      tree _q190 = gimple_assign_rhs1 (_a8);
																						      _q190 = do_valueize (valueize, _q190);
																						      switch (TREE_CODE (_q190))
																						        {
																							case SSA_NAME:
																							  if (gimple *_d9 = get_def (valueize, _q190))
																							    {
																							      if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																							        switch (gimple_assign_rhs_code (_a9))
																								  {
																								  CASE_CONVERT:
																								    {
																								      tree _q200 = gimple_assign_rhs1 (_a9);
																								      _q200 = do_valueize (valueize, _q200);
																								      switch (TREE_CODE (_q200))
																								        {
																									case SSA_NAME:
																									  if (gimple *_d10 = get_def (valueize, _q200))
																									    {
																									      if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																									        switch (gimple_assign_rhs_code (_a10))
																										  {
																										  case LT_EXPR:
																										    {
																										      tree _q210 = gimple_assign_rhs1 (_a10);
																										      _q210 = do_valueize (valueize, _q210);
																										      tree _q211 = gimple_assign_rhs2 (_a10);
																										      _q211 = do_valueize (valueize, _q211);
																										      if ((_q210 == _q50 && ! TREE_SIDE_EFFECTS (_q210)) || (operand_equal_p (_q210, _q50, 0) && types_match (_q210, _q50)))
																											{
																											  if (integer_zerop (_q211))
																											    {
																											      if (gimple_max_value (_q181, valueize))
																												{
																												  {
																												    tree captures[3] ATTRIBUTE_UNUSED = { _q50, _q51, _q81 };
																												    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												      {
																													{
																													  res_ops[0] = captures[0];
																													  res_ops[1] = captures[1];
																													  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													  return true;
																													}
																												      }
																												  }
																											        }
																											    }
																										        }
																										      break;
																										    }
																										  default:;
																										  }
																									    }
																									  break;
																								        default:;
																								        }
																								      break;
																								    }
																								  default:;
																								  }
																							    }
																							  break;
																						        default:;
																						        }
																						      break;
																						    }
																						  default:;
																						  }
																					    }
																					  break;
																				        default:;
																				        }
																				    if (gimple_max_value (_q180, valueize))
																				      {
																					switch (TREE_CODE (_q181))
																					  {
																					  case SSA_NAME:
																					    if (gimple *_d8 = get_def (valueize, _q181))
																					      {
																						if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																						  switch (gimple_assign_rhs_code (_a8))
																						    {
																						    case NEGATE_EXPR:
																						      {
																							tree _q200 = gimple_assign_rhs1 (_a8);
																							_q200 = do_valueize (valueize, _q200);
																							switch (TREE_CODE (_q200))
																							  {
																							  case SSA_NAME:
																							    if (gimple *_d9 = get_def (valueize, _q200))
																							      {
																								if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																								  switch (gimple_assign_rhs_code (_a9))
																								    {
																								    CASE_CONVERT:
																								      {
																									tree _q210 = gimple_assign_rhs1 (_a9);
																									_q210 = do_valueize (valueize, _q210);
																									switch (TREE_CODE (_q210))
																									  {
																									  case SSA_NAME:
																									    if (gimple *_d10 = get_def (valueize, _q210))
																									      {
																										if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																										  switch (gimple_assign_rhs_code (_a10))
																										    {
																										    case LT_EXPR:
																										      {
																											tree _q220 = gimple_assign_rhs1 (_a10);
																											_q220 = do_valueize (valueize, _q220);
																											tree _q221 = gimple_assign_rhs2 (_a10);
																											_q221 = do_valueize (valueize, _q221);
																											if ((_q220 == _q50 && ! TREE_SIDE_EFFECTS (_q220)) || (operand_equal_p (_q220, _q50, 0) && types_match (_q220, _q50)))
																											  {
																											    if (integer_zerop (_q221))
																											      {
																												{
																												  tree captures[3] ATTRIBUTE_UNUSED = { _q50, _q51, _q81 };
																												  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												    {
																												      {
																													res_ops[0] = captures[0];
																													res_ops[1] = captures[1];
																													if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													return true;
																												      }
																												    }
																												}
																											      }
																											  }
																										        break;
																										      }
																										    default:;
																										    }
																									      }
																									    break;
																								          default:;
																								          }
																								        break;
																								      }
																								    default:;
																								    }
																							      }
																							    break;
																						          default:;
																						          }
																						        break;
																						      }
																						    default:;
																						    }
																					      }
																					    break;
																				          default:;
																				          }
																				      }
																				      break;
																				    }
																				  default:;
																				  }
																			    }
																			  break;
																		        default:;
																		        }
																		    }
																	        }
																	    }
																        }
																    }
																  }
															      }
															  }
														          break;
														        }
														      default:;
														      }
													        }
													      break;
													    default:;
													    }
												        }
												    }
												  }
												if ((_q80 == _q51 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q51, 0) && types_match (_q80, _q51)))
												  {
												    {
												      tree _q81_pops[1];
												      if (gimple_nop_convert (_q81, _q81_pops, valueize))
												        {
													  tree _q100 = _q81_pops[0];
													  switch (TREE_CODE (_q100))
													    {
													    case SSA_NAME:
													      if (gimple *_d6 = get_def (valueize, _q100))
													        {
														  if (gassign *_a6 = dyn_cast <gassign *> (_d6))
														    switch (gimple_assign_rhs_code (_a6))
														      {
														      case PLUS_EXPR:
														        {
															  tree _q110 = gimple_assign_rhs1 (_a6);
															  _q110 = do_valueize (valueize, _q110);
															  tree _q111 = gimple_assign_rhs2 (_a6);
															  _q111 = do_valueize (valueize, _q111);
															  if (tree_swap_operands_p (_q110, _q111))
															    std::swap (_q110, _q111);
															  {
															    tree _q110_pops[1];
															    if (gimple_nop_convert (_q110, _q110_pops, valueize))
															      {
																tree _q120 = _q110_pops[0];
																if ((_q120 == _q51 && ! TREE_SIDE_EFFECTS (_q120)) || (operand_equal_p (_q120, _q51, 0) && types_match (_q120, _q51)))
																  {
																    {
																      tree _q111_pops[1];
																      if (gimple_nop_convert (_q111, _q111_pops, valueize))
																        {
																	  tree _q140 = _q111_pops[0];
																	  if ((_q140 == _q50 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q50, 0) && types_match (_q140, _q50)))
																	    {
																	      if (integer_zerop (_q21))
																		{
																		  if ((_p1 == _q81 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q81, 0) && types_match (_p1, _q81)))
																		    {
																		      switch (TREE_CODE (_p2))
																		        {
																			case SSA_NAME:
																			  if (gimple *_d7 = get_def (valueize, _p2))
																			    {
																			      if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																			        switch (gimple_assign_rhs_code (_a7))
																				  {
																				  case BIT_XOR_EXPR:
																				    {
																				      tree _q180 = gimple_assign_rhs1 (_a7);
																				      _q180 = do_valueize (valueize, _q180);
																				      tree _q181 = gimple_assign_rhs2 (_a7);
																				      _q181 = do_valueize (valueize, _q181);
																				      if (tree_swap_operands_p (_q180, _q181))
																				        std::swap (_q180, _q181);
																				      switch (TREE_CODE (_q180))
																				        {
																					case SSA_NAME:
																					  if (gimple *_d8 = get_def (valueize, _q180))
																					    {
																					      if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																					        switch (gimple_assign_rhs_code (_a8))
																						  {
																						  case NEGATE_EXPR:
																						    {
																						      tree _q190 = gimple_assign_rhs1 (_a8);
																						      _q190 = do_valueize (valueize, _q190);
																						      switch (TREE_CODE (_q190))
																						        {
																							case SSA_NAME:
																							  if (gimple *_d9 = get_def (valueize, _q190))
																							    {
																							      if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																							        switch (gimple_assign_rhs_code (_a9))
																								  {
																								  CASE_CONVERT:
																								    {
																								      tree _q200 = gimple_assign_rhs1 (_a9);
																								      _q200 = do_valueize (valueize, _q200);
																								      switch (TREE_CODE (_q200))
																								        {
																									case SSA_NAME:
																									  if (gimple *_d10 = get_def (valueize, _q200))
																									    {
																									      if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																									        switch (gimple_assign_rhs_code (_a10))
																										  {
																										  case LT_EXPR:
																										    {
																										      tree _q210 = gimple_assign_rhs1 (_a10);
																										      _q210 = do_valueize (valueize, _q210);
																										      tree _q211 = gimple_assign_rhs2 (_a10);
																										      _q211 = do_valueize (valueize, _q211);
																										      if ((_q210 == _q51 && ! TREE_SIDE_EFFECTS (_q210)) || (operand_equal_p (_q210, _q51, 0) && types_match (_q210, _q51)))
																											{
																											  if (integer_zerop (_q211))
																											    {
																											      if (gimple_max_value (_q181, valueize))
																												{
																												  {
																												    tree captures[3] ATTRIBUTE_UNUSED = { _q51, _q50, _q81 };
																												    if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												      {
																													{
																													  res_ops[0] = captures[0];
																													  res_ops[1] = captures[1];
																													  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													  return true;
																													}
																												      }
																												  }
																											        }
																											    }
																										        }
																										      break;
																										    }
																										  default:;
																										  }
																									    }
																									  break;
																								        default:;
																								        }
																								      break;
																								    }
																								  default:;
																								  }
																							    }
																							  break;
																						        default:;
																						        }
																						      break;
																						    }
																						  default:;
																						  }
																					    }
																					  break;
																				        default:;
																				        }
																				    if (gimple_max_value (_q180, valueize))
																				      {
																					switch (TREE_CODE (_q181))
																					  {
																					  case SSA_NAME:
																					    if (gimple *_d8 = get_def (valueize, _q181))
																					      {
																						if (gassign *_a8 = dyn_cast <gassign *> (_d8))
																						  switch (gimple_assign_rhs_code (_a8))
																						    {
																						    case NEGATE_EXPR:
																						      {
																							tree _q200 = gimple_assign_rhs1 (_a8);
																							_q200 = do_valueize (valueize, _q200);
																							switch (TREE_CODE (_q200))
																							  {
																							  case SSA_NAME:
																							    if (gimple *_d9 = get_def (valueize, _q200))
																							      {
																								if (gassign *_a9 = dyn_cast <gassign *> (_d9))
																								  switch (gimple_assign_rhs_code (_a9))
																								    {
																								    CASE_CONVERT:
																								      {
																									tree _q210 = gimple_assign_rhs1 (_a9);
																									_q210 = do_valueize (valueize, _q210);
																									switch (TREE_CODE (_q210))
																									  {
																									  case SSA_NAME:
																									    if (gimple *_d10 = get_def (valueize, _q210))
																									      {
																										if (gassign *_a10 = dyn_cast <gassign *> (_d10))
																										  switch (gimple_assign_rhs_code (_a10))
																										    {
																										    case LT_EXPR:
																										      {
																											tree _q220 = gimple_assign_rhs1 (_a10);
																											_q220 = do_valueize (valueize, _q220);
																											tree _q221 = gimple_assign_rhs2 (_a10);
																											_q221 = do_valueize (valueize, _q221);
																											if ((_q220 == _q51 && ! TREE_SIDE_EFFECTS (_q220)) || (operand_equal_p (_q220, _q51, 0) && types_match (_q220, _q51)))
																											  {
																											    if (integer_zerop (_q221))
																											      {
																												{
																												  tree captures[3] ATTRIBUTE_UNUSED = { _q51, _q50, _q81 };
																												  if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																												    {
																												      {
																													res_ops[0] = captures[0];
																													res_ops[1] = captures[1];
																													if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 73, __FILE__, __LINE__, false);
																													return true;
																												      }
																												    }
																												}
																											      }
																											  }
																										        break;
																										      }
																										    default:;
																										    }
																									      }
																									    break;
																								          default:;
																								          }
																								        break;
																								      }
																								    default:;
																								    }
																							      }
																							    break;
																						          default:;
																						          }
																						        break;
																						      }
																						    default:;
																						    }
																					      }
																					    break;
																				          default:;
																				          }
																				      }
																				      break;
																				    }
																				  default:;
																				  }
																			    }
																			  break;
																		        default:;
																		        }
																		    }
																	        }
																	    }
																        }
																    }
																  }
															      }
															  }
														          break;
														        }
														      default:;
														      }
													        }
													      break;
													    default:;
													    }
												        }
												    }
												  }
											        break;
											      }
											    default:;
											    }
										      }
										    break;
									          default:;
									          }
									        break;
									      }
									    default:;
									    }
								      }
								    break;
							          default:;
							          }
							        break;
							      }
							    default:;
							    }
						      }
						    break;
					          default:;
					          }
					        break;
					      }
					    default:;
					    }
				      }
				    break;
			          default:;
			          }
			      }
			  }
		        break;
		      }
		    case BIT_AND_EXPR:
		      {
			tree _q20 = TREE_OPERAND (_p0, 0);
			if ((TREE_CODE (_q20) == SSA_NAME
			     || is_gimple_min_invariant (_q20)))
			  {
			    _q20 = do_valueize (valueize, _q20);
			    tree _q21 = TREE_OPERAND (_p0, 1);
			    if ((TREE_CODE (_q21) == SSA_NAME
			         || is_gimple_min_invariant (_q21)))
			      {
				_q21 = do_valueize (valueize, _q21);
				if (tree_swap_operands_p (_q20, _q21))
				  std::swap (_q20, _q21);
				switch (TREE_CODE (_q20))
				  {
				  case SSA_NAME:
				    if (gimple *_d2 = get_def (valueize, _q20))
				      {
					if (gassign *_a2 = dyn_cast <gassign *> (_d2))
					  switch (gimple_assign_rhs_code (_a2))
					    {
					    case LT_EXPR:
					      {
						tree _q30 = gimple_assign_rhs1 (_a2);
						_q30 = do_valueize (valueize, _q30);
						tree _q31 = gimple_assign_rhs2 (_a2);
						_q31 = do_valueize (valueize, _q31);
						switch (TREE_CODE (_q30))
						  {
						  case SSA_NAME:
						    if (gimple *_d3 = get_def (valueize, _q30))
						      {
							if (gassign *_a3 = dyn_cast <gassign *> (_d3))
							  switch (gimple_assign_rhs_code (_a3))
							    {
							    case BIT_XOR_EXPR:
							      {
								tree _q40 = gimple_assign_rhs1 (_a3);
								_q40 = do_valueize (valueize, _q40);
								tree _q41 = gimple_assign_rhs2 (_a3);
								_q41 = do_valueize (valueize, _q41);
								if (tree_swap_operands_p (_q40, _q41))
								  std::swap (_q40, _q41);
								{
								  tree _q41_pops[1];
								  if (gimple_nop_convert (_q41, _q41_pops, valueize))
								    {
								      tree _q60 = _q41_pops[0];
								      switch (TREE_CODE (_q60))
								        {
									case SSA_NAME:
									  if (gimple *_d4 = get_def (valueize, _q60))
									    {
									      if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									        switch (gimple_assign_rhs_code (_a4))
										  {
										  case PLUS_EXPR:
										    {
										      tree _q70 = gimple_assign_rhs1 (_a4);
										      _q70 = do_valueize (valueize, _q70);
										      tree _q71 = gimple_assign_rhs2 (_a4);
										      _q71 = do_valueize (valueize, _q71);
										      if (tree_swap_operands_p (_q70, _q71))
										        std::swap (_q70, _q71);
										      {
											tree _q70_pops[1];
											if (gimple_nop_convert (_q70, _q70_pops, valueize))
											  {
											    tree _q80 = _q70_pops[0];
											    if ((_q80 == _q40 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q40, 0) && types_match (_q80, _q40)))
											      {
												{
												  tree _q71_pops[1];
												  if (gimple_nop_convert (_q71, _q71_pops, valueize))
												    {
												      tree _q100 = _q71_pops[0];
												      if (integer_zerop (_q31))
													{
													  switch (TREE_CODE (_q21))
													    {
													    case SSA_NAME:
													      if (gimple *_d5 = get_def (valueize, _q21))
													        {
														  if (gassign *_a5 = dyn_cast <gassign *> (_d5))
														    switch (gimple_assign_rhs_code (_a5))
														      {
														      case GE_EXPR:
														        {
															  tree _q130 = gimple_assign_rhs1 (_a5);
															  _q130 = do_valueize (valueize, _q130);
															  tree _q131 = gimple_assign_rhs2 (_a5);
															  _q131 = do_valueize (valueize, _q131);
															  switch (TREE_CODE (_q130))
															    {
															    case SSA_NAME:
															      if (gimple *_d6 = get_def (valueize, _q130))
															        {
																  if (gassign *_a6 = dyn_cast <gassign *> (_d6))
																    switch (gimple_assign_rhs_code (_a6))
																      {
																      case BIT_XOR_EXPR:
																        {
																	  tree _q140 = gimple_assign_rhs1 (_a6);
																	  _q140 = do_valueize (valueize, _q140);
																	  tree _q141 = gimple_assign_rhs2 (_a6);
																	  _q141 = do_valueize (valueize, _q141);
																	  if (tree_swap_operands_p (_q140, _q141))
																	    std::swap (_q140, _q141);
																	  if ((_q140 == _q40 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q40, 0) && types_match (_q140, _q40)))
																	    {
																	      if ((_q141 == _q100 && ! TREE_SIDE_EFFECTS (_q141)) || (operand_equal_p (_q141, _q100, 0) && types_match (_q141, _q100)))
																		{
																		  if (integer_zerop (_q131))
																		    {
																		      {
																			tree _p1_pops[1];
																			if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																			  {
																			    tree _q180 = _p1_pops[0];
																			    if ((_q180 == _q40 && ! TREE_SIDE_EFFECTS (_q180)) || (operand_equal_p (_q180, _q40, 0) && types_match (_q180, _q40)))
																			      {
																				if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																				  {
																				    {
																				      tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																				      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																					{
																					  {
																					    res_ops[0] = captures[0];
																					    res_ops[1] = captures[1];
																					    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 74, __FILE__, __LINE__, false);
																					    return true;
																					  }
																					}
																				    }
																				  }
																			      }
																			  }
																		      }
																		    }
																	        }
																	    }
																	  if ((_q140 == _q100 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q100, 0) && types_match (_q140, _q100)))
																	    {
																	      if ((_q141 == _q40 && ! TREE_SIDE_EFFECTS (_q141)) || (operand_equal_p (_q141, _q40, 0) && types_match (_q141, _q40)))
																		{
																		  if (integer_zerop (_q131))
																		    {
																		      {
																			tree _p1_pops[1];
																			if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																			  {
																			    tree _q180 = _p1_pops[0];
																			    if ((_q180 == _q40 && ! TREE_SIDE_EFFECTS (_q180)) || (operand_equal_p (_q180, _q40, 0) && types_match (_q180, _q40)))
																			      {
																				if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																				  {
																				    {
																				      tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																				      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																					{
																					  {
																					    res_ops[0] = captures[0];
																					    res_ops[1] = captures[1];
																					    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 74, __FILE__, __LINE__, false);
																					    return true;
																					  }
																					}
																				    }
																				  }
																			      }
																			  }
																		      }
																		    }
																	        }
																	    }
																          break;
																        }
																      default:;
																      }
															        }
															      break;
															    default:;
															    }
														          break;
														        }
														      case BIT_NOT_EXPR:
														        {
															  tree _q130 = gimple_assign_rhs1 (_a5);
															  _q130 = do_valueize (valueize, _q130);
															  switch (TREE_CODE (_q130))
															    {
															    case SSA_NAME:
															      if (gimple *_d6 = get_def (valueize, _q130))
															        {
																  if (gassign *_a6 = dyn_cast <gassign *> (_d6))
																    switch (gimple_assign_rhs_code (_a6))
																      {
																      case LT_EXPR:
																        {
																	  tree _q140 = gimple_assign_rhs1 (_a6);
																	  _q140 = do_valueize (valueize, _q140);
																	  tree _q141 = gimple_assign_rhs2 (_a6);
																	  _q141 = do_valueize (valueize, _q141);
																	  switch (TREE_CODE (_q140))
																	    {
																	    case SSA_NAME:
																	      if (gimple *_d7 = get_def (valueize, _q140))
																	        {
																		  if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																		    switch (gimple_assign_rhs_code (_a7))
																		      {
																		      case BIT_XOR_EXPR:
																		        {
																			  tree _q150 = gimple_assign_rhs1 (_a7);
																			  _q150 = do_valueize (valueize, _q150);
																			  tree _q151 = gimple_assign_rhs2 (_a7);
																			  _q151 = do_valueize (valueize, _q151);
																			  if (tree_swap_operands_p (_q150, _q151))
																			    std::swap (_q150, _q151);
																			  if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																			    {
																			      if ((_q151 == _q100 && ! TREE_SIDE_EFFECTS (_q151)) || (operand_equal_p (_q151, _q100, 0) && types_match (_q151, _q100)))
																				{
																				  if (integer_zerop (_q141))
																				    {
																				      {
																					tree _p1_pops[1];
																					if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																					  {
																					    tree _q190 = _p1_pops[0];
																					    if ((_q190 == _q40 && ! TREE_SIDE_EFFECTS (_q190)) || (operand_equal_p (_q190, _q40, 0) && types_match (_q190, _q40)))
																					      {
																						if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																						  {
																						    {
																						      tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																						      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																							{
																							  {
																							    res_ops[0] = captures[0];
																							    res_ops[1] = captures[1];
																							    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 75, __FILE__, __LINE__, false);
																							    return true;
																							  }
																							}
																						    }
																						  }
																					      }
																					  }
																				      }
																				    }
																			        }
																			    }
																			  if ((_q150 == _q100 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q100, 0) && types_match (_q150, _q100)))
																			    {
																			      if ((_q151 == _q40 && ! TREE_SIDE_EFFECTS (_q151)) || (operand_equal_p (_q151, _q40, 0) && types_match (_q151, _q40)))
																				{
																				  if (integer_zerop (_q141))
																				    {
																				      {
																					tree _p1_pops[1];
																					if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																					  {
																					    tree _q190 = _p1_pops[0];
																					    if ((_q190 == _q40 && ! TREE_SIDE_EFFECTS (_q190)) || (operand_equal_p (_q190, _q40, 0) && types_match (_q190, _q40)))
																					      {
																						if ((_p2 == _q41 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q41, 0) && types_match (_p2, _q41)))
																						  {
																						    {
																						      tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q100, _q41 };
																						      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																							{
																							  {
																							    res_ops[0] = captures[0];
																							    res_ops[1] = captures[1];
																							    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 75, __FILE__, __LINE__, false);
																							    return true;
																							  }
																							}
																						    }
																						  }
																					      }
																					  }
																				      }
																				    }
																			        }
																			    }
																		          break;
																		        }
																		      default:;
																		      }
																	        }
																	      break;
																	    default:;
																	    }
																          break;
																        }
																      default:;
																      }
															        }
															      break;
															    default:;
															    }
														          break;
														        }
														      default:;
														      }
													        }
													      break;
													    default:;
													    }
												        }
												    }
												}
											      }
											  }
										      }
										      break;
										    }
										  default:;
										  }
									    }
									  break;
								        default:;
								        }
								    }
								}
							        break;
							      }
							    default:;
							    }
						      }
						    break;
					          default:;
					          }
					        break;
					      }
					    case GE_EXPR:
					      {
						tree _q30 = gimple_assign_rhs1 (_a2);
						_q30 = do_valueize (valueize, _q30);
						tree _q31 = gimple_assign_rhs2 (_a2);
						_q31 = do_valueize (valueize, _q31);
						switch (TREE_CODE (_q30))
						  {
						  case SSA_NAME:
						    if (gimple *_d3 = get_def (valueize, _q30))
						      {
							if (gassign *_a3 = dyn_cast <gassign *> (_d3))
							  switch (gimple_assign_rhs_code (_a3))
							    {
							    case BIT_XOR_EXPR:
							      {
								tree _q40 = gimple_assign_rhs1 (_a3);
								_q40 = do_valueize (valueize, _q40);
								tree _q41 = gimple_assign_rhs2 (_a3);
								_q41 = do_valueize (valueize, _q41);
								if (tree_swap_operands_p (_q40, _q41))
								  std::swap (_q40, _q41);
								if (integer_zerop (_q31))
								  {
								    switch (TREE_CODE (_q21))
								      {
								      case SSA_NAME:
								        if (gimple *_d4 = get_def (valueize, _q21))
								          {
									    if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									      switch (gimple_assign_rhs_code (_a4))
										{
										case LT_EXPR:
										  {
										    tree _q80 = gimple_assign_rhs1 (_a4);
										    _q80 = do_valueize (valueize, _q80);
										    tree _q81 = gimple_assign_rhs2 (_a4);
										    _q81 = do_valueize (valueize, _q81);
										    switch (TREE_CODE (_q80))
										      {
										      case SSA_NAME:
										        if (gimple *_d5 = get_def (valueize, _q80))
										          {
											    if (gassign *_a5 = dyn_cast <gassign *> (_d5))
											      switch (gimple_assign_rhs_code (_a5))
												{
												case BIT_XOR_EXPR:
												  {
												    tree _q90 = gimple_assign_rhs1 (_a5);
												    _q90 = do_valueize (valueize, _q90);
												    tree _q91 = gimple_assign_rhs2 (_a5);
												    _q91 = do_valueize (valueize, _q91);
												    if (tree_swap_operands_p (_q90, _q91))
												      std::swap (_q90, _q91);
												    if ((_q90 == _q40 && ! TREE_SIDE_EFFECTS (_q90)) || (operand_equal_p (_q90, _q40, 0) && types_match (_q90, _q40)))
												      {
													{
													  tree _q91_pops[1];
													  if (gimple_nop_convert (_q91, _q91_pops, valueize))
													    {
													      tree _q110 = _q91_pops[0];
													      switch (TREE_CODE (_q110))
													        {
														case SSA_NAME:
														  if (gimple *_d6 = get_def (valueize, _q110))
														    {
														      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
														        switch (gimple_assign_rhs_code (_a6))
															  {
															  case PLUS_EXPR:
															    {
															      tree _q120 = gimple_assign_rhs1 (_a6);
															      _q120 = do_valueize (valueize, _q120);
															      tree _q121 = gimple_assign_rhs2 (_a6);
															      _q121 = do_valueize (valueize, _q121);
															      if (tree_swap_operands_p (_q120, _q121))
															        std::swap (_q120, _q121);
															      {
																tree _q120_pops[1];
																if (gimple_nop_convert (_q120, _q120_pops, valueize))
																  {
																    tree _q130 = _q120_pops[0];
																    if ((_q130 == _q40 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q40, 0) && types_match (_q130, _q40)))
																      {
																	{
																	  tree _q121_pops[1];
																	  if (gimple_nop_convert (_q121, _q121_pops, valueize))
																	    {
																	      tree _q150 = _q121_pops[0];
																	      if ((_q150 == _q41 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q41, 0) && types_match (_q150, _q41)))
																		{
																		  if (integer_zerop (_q81))
																		    {
																		      {
																			tree _p1_pops[1];
																			if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																			  {
																			    tree _q180 = _p1_pops[0];
																			    if ((_q180 == _q40 && ! TREE_SIDE_EFFECTS (_q180)) || (operand_equal_p (_q180, _q40, 0) && types_match (_q180, _q40)))
																			      {
																				if ((_p2 == _q91 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q91, 0) && types_match (_p2, _q91)))
																				  {
																				    {
																				      tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q41, _q91 };
																				      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																					{
																					  {
																					    res_ops[0] = captures[0];
																					    res_ops[1] = captures[1];
																					    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 74, __FILE__, __LINE__, false);
																					    return true;
																					  }
																					}
																				    }
																				  }
																			      }
																			  }
																		      }
																		    }
																	        }
																	    }
																	}
																      }
																  }
															      }
															      break;
															    }
															  default:;
															  }
														    }
														  break;
													        default:;
													        }
													    }
													}
												      }
												    if ((_q90 == _q41 && ! TREE_SIDE_EFFECTS (_q90)) || (operand_equal_p (_q90, _q41, 0) && types_match (_q90, _q41)))
												      {
													{
													  tree _q91_pops[1];
													  if (gimple_nop_convert (_q91, _q91_pops, valueize))
													    {
													      tree _q110 = _q91_pops[0];
													      switch (TREE_CODE (_q110))
													        {
														case SSA_NAME:
														  if (gimple *_d6 = get_def (valueize, _q110))
														    {
														      if (gassign *_a6 = dyn_cast <gassign *> (_d6))
														        switch (gimple_assign_rhs_code (_a6))
															  {
															  case PLUS_EXPR:
															    {
															      tree _q120 = gimple_assign_rhs1 (_a6);
															      _q120 = do_valueize (valueize, _q120);
															      tree _q121 = gimple_assign_rhs2 (_a6);
															      _q121 = do_valueize (valueize, _q121);
															      if (tree_swap_operands_p (_q120, _q121))
															        std::swap (_q120, _q121);
															      {
																tree _q120_pops[1];
																if (gimple_nop_convert (_q120, _q120_pops, valueize))
																  {
																    tree _q130 = _q120_pops[0];
																    if ((_q130 == _q41 && ! TREE_SIDE_EFFECTS (_q130)) || (operand_equal_p (_q130, _q41, 0) && types_match (_q130, _q41)))
																      {
																	{
																	  tree _q121_pops[1];
																	  if (gimple_nop_convert (_q121, _q121_pops, valueize))
																	    {
																	      tree _q150 = _q121_pops[0];
																	      if ((_q150 == _q40 && ! TREE_SIDE_EFFECTS (_q150)) || (operand_equal_p (_q150, _q40, 0) && types_match (_q150, _q40)))
																		{
																		  if (integer_zerop (_q81))
																		    {
																		      {
																			tree _p1_pops[1];
																			if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																			  {
																			    tree _q180 = _p1_pops[0];
																			    if ((_q180 == _q41 && ! TREE_SIDE_EFFECTS (_q180)) || (operand_equal_p (_q180, _q41, 0) && types_match (_q180, _q41)))
																			      {
																				if ((_p2 == _q91 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q91, 0) && types_match (_p2, _q91)))
																				  {
																				    {
																				      tree captures[3] ATTRIBUTE_UNUSED = { _q41, _q40, _q91 };
																				      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																					{
																					  {
																					    res_ops[0] = captures[0];
																					    res_ops[1] = captures[1];
																					    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 74, __FILE__, __LINE__, false);
																					    return true;
																					  }
																					}
																				    }
																				  }
																			      }
																			  }
																		      }
																		    }
																	        }
																	    }
																	}
																      }
																  }
															      }
															      break;
															    }
															  default:;
															  }
														    }
														  break;
													        default:;
													        }
													    }
													}
												      }
												    break;
												  }
												default:;
												}
										          }
										        break;
										      default:;
										      }
										    break;
										  }
										default:;
										}
								          }
								        break;
								      default:;
								      }
								  }
							        break;
							      }
							    default:;
							    }
						      }
						    break;
					          default:;
					          }
					        break;
					      }
					    case BIT_NOT_EXPR:
					      {
						tree _q30 = gimple_assign_rhs1 (_a2);
						_q30 = do_valueize (valueize, _q30);
						switch (TREE_CODE (_q30))
						  {
						  case SSA_NAME:
						    if (gimple *_d3 = get_def (valueize, _q30))
						      {
							if (gassign *_a3 = dyn_cast <gassign *> (_d3))
							  switch (gimple_assign_rhs_code (_a3))
							    {
							    case LT_EXPR:
							      {
								tree _q40 = gimple_assign_rhs1 (_a3);
								_q40 = do_valueize (valueize, _q40);
								tree _q41 = gimple_assign_rhs2 (_a3);
								_q41 = do_valueize (valueize, _q41);
								switch (TREE_CODE (_q40))
								  {
								  case SSA_NAME:
								    if (gimple *_d4 = get_def (valueize, _q40))
								      {
									if (gassign *_a4 = dyn_cast <gassign *> (_d4))
									  switch (gimple_assign_rhs_code (_a4))
									    {
									    case BIT_XOR_EXPR:
									      {
										tree _q50 = gimple_assign_rhs1 (_a4);
										_q50 = do_valueize (valueize, _q50);
										tree _q51 = gimple_assign_rhs2 (_a4);
										_q51 = do_valueize (valueize, _q51);
										if (tree_swap_operands_p (_q50, _q51))
										  std::swap (_q50, _q51);
										if (integer_zerop (_q41))
										  {
										    switch (TREE_CODE (_q21))
										      {
										      case SSA_NAME:
										        if (gimple *_d5 = get_def (valueize, _q21))
										          {
											    if (gassign *_a5 = dyn_cast <gassign *> (_d5))
											      switch (gimple_assign_rhs_code (_a5))
												{
												case LT_EXPR:
												  {
												    tree _q90 = gimple_assign_rhs1 (_a5);
												    _q90 = do_valueize (valueize, _q90);
												    tree _q91 = gimple_assign_rhs2 (_a5);
												    _q91 = do_valueize (valueize, _q91);
												    switch (TREE_CODE (_q90))
												      {
												      case SSA_NAME:
												        if (gimple *_d6 = get_def (valueize, _q90))
												          {
													    if (gassign *_a6 = dyn_cast <gassign *> (_d6))
													      switch (gimple_assign_rhs_code (_a6))
														{
														case BIT_XOR_EXPR:
														  {
														    tree _q100 = gimple_assign_rhs1 (_a6);
														    _q100 = do_valueize (valueize, _q100);
														    tree _q101 = gimple_assign_rhs2 (_a6);
														    _q101 = do_valueize (valueize, _q101);
														    if (tree_swap_operands_p (_q100, _q101))
														      std::swap (_q100, _q101);
														    if ((_q100 == _q50 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q50, 0) && types_match (_q100, _q50)))
														      {
															{
															  tree _q101_pops[1];
															  if (gimple_nop_convert (_q101, _q101_pops, valueize))
															    {
															      tree _q120 = _q101_pops[0];
															      switch (TREE_CODE (_q120))
															        {
																case SSA_NAME:
																  if (gimple *_d7 = get_def (valueize, _q120))
																    {
																      if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																        switch (gimple_assign_rhs_code (_a7))
																	  {
																	  case PLUS_EXPR:
																	    {
																	      tree _q130 = gimple_assign_rhs1 (_a7);
																	      _q130 = do_valueize (valueize, _q130);
																	      tree _q131 = gimple_assign_rhs2 (_a7);
																	      _q131 = do_valueize (valueize, _q131);
																	      if (tree_swap_operands_p (_q130, _q131))
																	        std::swap (_q130, _q131);
																	      {
																		tree _q130_pops[1];
																		if (gimple_nop_convert (_q130, _q130_pops, valueize))
																		  {
																		    tree _q140 = _q130_pops[0];
																		    if ((_q140 == _q50 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q50, 0) && types_match (_q140, _q50)))
																		      {
																			{
																			  tree _q131_pops[1];
																			  if (gimple_nop_convert (_q131, _q131_pops, valueize))
																			    {
																			      tree _q160 = _q131_pops[0];
																			      if ((_q160 == _q51 && ! TREE_SIDE_EFFECTS (_q160)) || (operand_equal_p (_q160, _q51, 0) && types_match (_q160, _q51)))
																				{
																				  if (integer_zerop (_q91))
																				    {
																				      {
																					tree _p1_pops[1];
																					if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																					  {
																					    tree _q190 = _p1_pops[0];
																					    if ((_q190 == _q50 && ! TREE_SIDE_EFFECTS (_q190)) || (operand_equal_p (_q190, _q50, 0) && types_match (_q190, _q50)))
																					      {
																						if ((_p2 == _q101 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q101, 0) && types_match (_p2, _q101)))
																						  {
																						    {
																						      tree captures[3] ATTRIBUTE_UNUSED = { _q50, _q51, _q101 };
																						      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																							{
																							  {
																							    res_ops[0] = captures[0];
																							    res_ops[1] = captures[1];
																							    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 75, __FILE__, __LINE__, false);
																							    return true;
																							  }
																							}
																						    }
																						  }
																					      }
																					  }
																				      }
																				    }
																			        }
																			    }
																			}
																		      }
																		  }
																	      }
																	      break;
																	    }
																	  default:;
																	  }
																    }
																  break;
															        default:;
															        }
															    }
															}
														      }
														    if ((_q100 == _q51 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q51, 0) && types_match (_q100, _q51)))
														      {
															{
															  tree _q101_pops[1];
															  if (gimple_nop_convert (_q101, _q101_pops, valueize))
															    {
															      tree _q120 = _q101_pops[0];
															      switch (TREE_CODE (_q120))
															        {
																case SSA_NAME:
																  if (gimple *_d7 = get_def (valueize, _q120))
																    {
																      if (gassign *_a7 = dyn_cast <gassign *> (_d7))
																        switch (gimple_assign_rhs_code (_a7))
																	  {
																	  case PLUS_EXPR:
																	    {
																	      tree _q130 = gimple_assign_rhs1 (_a7);
																	      _q130 = do_valueize (valueize, _q130);
																	      tree _q131 = gimple_assign_rhs2 (_a7);
																	      _q131 = do_valueize (valueize, _q131);
																	      if (tree_swap_operands_p (_q130, _q131))
																	        std::swap (_q130, _q131);
																	      {
																		tree _q130_pops[1];
																		if (gimple_nop_convert (_q130, _q130_pops, valueize))
																		  {
																		    tree _q140 = _q130_pops[0];
																		    if ((_q140 == _q51 && ! TREE_SIDE_EFFECTS (_q140)) || (operand_equal_p (_q140, _q51, 0) && types_match (_q140, _q51)))
																		      {
																			{
																			  tree _q131_pops[1];
																			  if (gimple_nop_convert (_q131, _q131_pops, valueize))
																			    {
																			      tree _q160 = _q131_pops[0];
																			      if ((_q160 == _q50 && ! TREE_SIDE_EFFECTS (_q160)) || (operand_equal_p (_q160, _q50, 0) && types_match (_q160, _q50)))
																				{
																				  if (integer_zerop (_q91))
																				    {
																				      {
																					tree _p1_pops[1];
																					if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
																					  {
																					    tree _q190 = _p1_pops[0];
																					    if ((_q190 == _q51 && ! TREE_SIDE_EFFECTS (_q190)) || (operand_equal_p (_q190, _q51, 0) && types_match (_q190, _q51)))
																					      {
																						if ((_p2 == _q101 && ! TREE_SIDE_EFFECTS (_p2)) || (operand_equal_p (_p2, _q101, 0) && types_match (_p2, _q101)))
																						  {
																						    {
																						      tree captures[3] ATTRIBUTE_UNUSED = { _q51, _q50, _q101 };
																						      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
																							{
																							  {
																							    res_ops[0] = captures[0];
																							    res_ops[1] = captures[1];
																							    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 75, __FILE__, __LINE__, false);
																							    return true;
																							  }
																							}
																						    }
																						  }
																					      }
																					  }
																				      }
																				    }
																			        }
																			    }
																			}
																		      }
																		  }
																	      }
																	      break;
																	    }
																	  default:;
																	  }
																    }
																  break;
															        default:;
															        }
															    }
															}
														      }
														    break;
														  }
														default:;
														}
												          }
												        break;
												      default:;
												      }
												    break;
												  }
												default:;
												}
										          }
										        break;
										      default:;
										      }
										  }
									        break;
									      }
									    default:;
									    }
								      }
								    break;
							          default:;
							          }
							        break;
							      }
							    default:;
							    }
						      }
						    break;
					          default:;
					          }
					        break;
					      }
					    default:;
					    }
				      }
				    break;
			          default:;
			          }
			      }
			  }
		        break;
		      }
		    case NE_EXPR:
		      {
			tree _q20 = TREE_OPERAND (_p0, 0);
			if ((TREE_CODE (_q20) == SSA_NAME
			     || is_gimple_min_invariant (_q20)))
			  {
			    _q20 = do_valueize (valueize, _q20);
			    tree _q21 = TREE_OPERAND (_p0, 1);
			    if ((TREE_CODE (_q21) == SSA_NAME
			         || is_gimple_min_invariant (_q21)))
			      {
				_q21 = do_valueize (valueize, _q21);
				if (tree_swap_operands_p (_q20, _q21))
				  std::swap (_q20, _q21);
				switch (TREE_CODE (_q20))
				  {
				  case SSA_NAME:
				    if (gimple *_d2 = get_def (valueize, _q20))
				      {
					if (gassign *_a2 = dyn_cast <gassign *> (_d2))
					  switch (gimple_assign_rhs_code (_a2))
					    {
					    case IMAGPART_EXPR:
					      {
						tree _q30 = TREE_OPERAND (gimple_assign_rhs1 (_a2), 0);
						if ((TREE_CODE (_q30) == SSA_NAME
						     || is_gimple_min_invariant (_q30)))
						  {
						    _q30 = do_valueize (valueize, _q30);
						    switch (TREE_CODE (_q30))
						      {
						      case SSA_NAME:
						        if (gimple *_d3 = get_def (valueize, _q30))
						          {
							    if (gcall *_c3 = dyn_cast <gcall *> (_d3))
							      switch (gimple_call_combined_fn (_c3))
								{
								case CFN_ADD_OVERFLOW:
								  if (gimple_call_num_args (_c3) == 2)
								    {
								      tree _q40 = gimple_call_arg (_c3, 0);
								      _q40 = do_valueize (valueize, _q40);
								      tree _q41 = gimple_call_arg (_c3, 1);
								      _q41 = do_valueize (valueize, _q41);
								      if (tree_swap_operands_p (_q40, _q41))
								        std::swap (_q40, _q41);
								      if (integer_zerop (_q21))
									{
									  {
									    tree _p1_pops[1];
									    if (gimple_signed_integer_sat_val (_p1, _p1_pops, valueize))
									      {
										tree _q80 = _p1_pops[0];
										if ((_q80 == _q40 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q40, 0) && types_match (_q80, _q40)))
										  {
										    switch (TREE_CODE (_p2))
										      {
										      case SSA_NAME:
										        if (gimple *_d4 = get_def (valueize, _p2))
										          {
											    if (gassign *_a4 = dyn_cast <gassign *> (_d4))
											      switch (gimple_assign_rhs_code (_a4))
												{
												case REALPART_EXPR:
												  {
												    tree _q100 = TREE_OPERAND (gimple_assign_rhs1 (_a4), 0);
												    if ((TREE_CODE (_q100) == SSA_NAME
												         || is_gimple_min_invariant (_q100)))
												      {
													_q100 = do_valueize (valueize, _q100);
													if ((_q100 == _q30 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q30, 0) && types_match (_q100, _q30)))
													  {
													    {
													      tree captures[3] ATTRIBUTE_UNUSED = { _q40, _q41, _q30 };
													      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
														{
														  {
														    res_ops[0] = captures[0];
														    res_ops[1] = captures[1];
														    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 76, __FILE__, __LINE__, false);
														    return true;
														  }
														}
													    }
													  }
												      }
												    break;
												  }
												default:;
												}
										          }
										        break;
										      default:;
										      }
										  }
										if ((_q80 == _q41 && ! TREE_SIDE_EFFECTS (_q80)) || (operand_equal_p (_q80, _q41, 0) && types_match (_q80, _q41)))
										  {
										    switch (TREE_CODE (_p2))
										      {
										      case SSA_NAME:
										        if (gimple *_d4 = get_def (valueize, _p2))
										          {
											    if (gassign *_a4 = dyn_cast <gassign *> (_d4))
											      switch (gimple_assign_rhs_code (_a4))
												{
												case REALPART_EXPR:
												  {
												    tree _q100 = TREE_OPERAND (gimple_assign_rhs1 (_a4), 0);
												    if ((TREE_CODE (_q100) == SSA_NAME
												         || is_gimple_min_invariant (_q100)))
												      {
													_q100 = do_valueize (valueize, _q100);
													if ((_q100 == _q30 && ! TREE_SIDE_EFFECTS (_q100)) || (operand_equal_p (_q100, _q30, 0) && types_match (_q100, _q30)))
													  {
													    {
													      tree captures[3] ATTRIBUTE_UNUSED = { _q41, _q40, _q30 };
													      if (INTEGRAL_TYPE_P (type) && !TYPE_UNSIGNED (type)
)
														{
														  {
														    res_ops[0] = captures[0];
														    res_ops[1] = captures[1];
														    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 76, __FILE__, __LINE__, false);
														    return true;
														  }
														}
													    }
													  }
												      }
												    break;
												  }
												default:;
												}
										          }
										        break;
										      default:;
										      }
										  }
									      }
									  }
								        }
								    }
								  break;
								default:;
								}
						          }
						        break;
						      default:;
						      }
						  }
					        break;
					      }
					    default:;
					    }
				      }
				    break;
			          default:;
			          }
			      }
			  }
		        break;
		      }
		    default:;
		    }
		}
	    }
        }
      break;
    default:;
    }
  return false;
}

bool
gimple_simplify_ROUND_MOD_EXPR (gimple_match_op *res_op, gimple_seq *seq,
                 tree (*valueize)(tree) ATTRIBUTE_UNUSED,
                 code_helper ARG_UNUSED (code), tree ARG_UNUSED (type), tree _p0, tree _p1)
{
  const bool debug_dump = dump_file && (dump_flags & TDF_FOLDING);
  if (integer_zerop (_p0))
    {
      {
	tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
	if (gimple_simplify_341 (res_op, seq, valueize, type, captures, ROUND_MOD_EXPR))
	  return true;
      }
    }
  if (integer_onep (_p1))
    {
      {
	tree captures[1] ATTRIBUTE_UNUSED = { _p0 };
	if (gimple_simplify_342 (res_op, seq, valueize, type, captures, ROUND_MOD_EXPR))
	  return true;
      }
    }
  if (integer_minus_onep (_p1))
    {
      {
	tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
	if (gimple_simplify_343 (res_op, seq, valueize, type, captures, ROUND_MOD_EXPR))
	  return true;
      }
    }
  if ((_p1 == _p0 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _p0, 0) && types_match (_p1, _p0)))
    {
      {
	tree captures[1] ATTRIBUTE_UNUSED = { _p0 };
	if (gimple_simplify_344 (res_op, seq, valueize, type, captures, ROUND_MOD_EXPR))
	  return true;
      }
    }
  switch (TREE_CODE (_p0))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p0))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case ROUND_MOD_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  if ((_p1 == _q21 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q21, 0) && types_match (_p1, _q21)))
		    {
		      {
			tree captures[3] ATTRIBUTE_UNUSED = { _p0, _q20, _q21 };
			if (gimple_simplify_345 (res_op, seq, valueize, type, captures, ROUND_MOD_EXPR))
			  return true;
		      }
		    }
	          break;
	        }
	      case MULT_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  if (tree_swap_operands_p (_q20, _q21))
		    std::swap (_q20, _q21);
		  switch (TREE_CODE (_q21))
		    {
		    case INTEGER_CST:
		      {
			switch (TREE_CODE (_p1))
			  {
			  case INTEGER_CST:
			    {
			      {
				tree captures[3] ATTRIBUTE_UNUSED = { _q20, _q21, _p1 };
				if (gimple_simplify_346 (res_op, seq, valueize, type, captures, ROUND_MOD_EXPR))
				  return true;
			      }
			      break;
			    }
		          default:;
		          }
		        break;
		      }
		    default:;
		    }
	          break;
	        }
	      case VEC_COND_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  tree _q22 = gimple_assign_rhs3 (_a1);
		  _q22 = do_valueize (valueize, _q22);
		  switch (TREE_CODE (_p1))
		    {
		    case SSA_NAME:
		      if (gimple *_d2 = get_def (valueize, _p1))
		        {
			  if (gassign *_a2 = dyn_cast <gassign *> (_d2))
			    switch (gimple_assign_rhs_code (_a2))
			      {
			      case VEC_COND_EXPR:
			        {
				  tree _q60 = gimple_assign_rhs1 (_a2);
				  _q60 = do_valueize (valueize, _q60);
				  tree _q61 = gimple_assign_rhs2 (_a2);
				  _q61 = do_valueize (valueize, _q61);
				  tree _q62 = gimple_assign_rhs3 (_a2);
				  _q62 = do_valueize (valueize, _q62);
				  if ((_q60 == _q20 && ! TREE_SIDE_EFFECTS (_q60)) || (operand_equal_p (_q60, _q20, 0) && types_match (_q60, _q20)))
				    {
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _q20, _q21, _q22, _p1, _q61, _q62 };
					if (VECTOR_TYPE_P (type)
 && (TREE_CODE_CLASS (ROUND_MOD_EXPR) != tcc_comparison
 || types_match (type, TREE_TYPE (captures[2]))
 || expand_vec_cond_expr_p (type, TREE_TYPE (captures[1]))
 || (optimize_vectors_before_lowering_p ()
 && !expand_vec_cond_expr_p (TREE_TYPE (captures[2]), TREE_TYPE (captures[1]))))
)
					  {
					    gimple_seq *lseq = seq;
					    if (lseq
					        && (!single_use (captures[0])
					            || !single_use (captures[4])))
					      lseq = NULL;
					    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2370;
					    {
					      res_op->set_op (VEC_COND_EXPR, type, 3);
					      res_op->ops[0] = captures[1];
					      {
						tree _o1[2], _r1;
						_o1[0] = captures[2];
						_o1[1] = captures[5];
						gimple_match_op tem_op (res_op->cond.any_else (), ROUND_MOD_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
						tem_op.resimplify (NULL, valueize);
						_r1 = maybe_push_res_to_seq (&tem_op, NULL);
						if (!_r1) goto next_after_fail2370;
						res_op->ops[1] = _r1;
					      }
					      {
						tree _o1[2], _r1;
						_o1[0] = captures[3];
						_o1[1] = captures[6];
						gimple_match_op tem_op (res_op->cond.any_else (), ROUND_MOD_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
						tem_op.resimplify (NULL, valueize);
						_r1 = maybe_push_res_to_seq (&tem_op, NULL);
						if (!_r1) goto next_after_fail2370;
						res_op->ops[2] = _r1;
					      }
					      res_op->resimplify (lseq, valueize);
					      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1022, __FILE__, __LINE__, true);
					      return true;
					    }
next_after_fail2370:;
					  }
				      }
				    }
			          break;
			        }
			      default:;
			      }
		        }
		      break;
		    default:;
		    }
		  {
		    tree captures[5] ATTRIBUTE_UNUSED = { _p0, _q20, _q21, _q22, _p1 };
		    if (VECTOR_TYPE_P (type)
 && (TREE_CODE_CLASS (ROUND_MOD_EXPR) != tcc_comparison
 || types_match (type, TREE_TYPE (captures[2]))
 || expand_vec_cond_expr_p (type, TREE_TYPE (captures[1]))
 || (optimize_vectors_before_lowering_p ()
 && !expand_vec_cond_expr_p (TREE_TYPE (captures[2]), TREE_TYPE (captures[1]))))
)
		      {
			gimple_seq *lseq = seq;
			if (lseq
			    && (!single_use (captures[0])))
			  lseq = NULL;
			if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2371;
			{
			  res_op->set_op (VEC_COND_EXPR, type, 3);
			  res_op->ops[0] = captures[1];
			  {
			    tree _o1[2], _r1;
			    _o1[0] = captures[2];
			    _o1[1] = captures[4];
			    gimple_match_op tem_op (res_op->cond.any_else (), ROUND_MOD_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
			    tem_op.resimplify (NULL, valueize);
			    _r1 = maybe_push_res_to_seq (&tem_op, NULL);
			    if (!_r1) goto next_after_fail2371;
			    res_op->ops[1] = _r1;
			  }
			  {
			    tree _o1[2], _r1;
			    _o1[0] = captures[3];
			    _o1[1] = captures[4];
			    gimple_match_op tem_op (res_op->cond.any_else (), ROUND_MOD_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
			    tem_op.resimplify (NULL, valueize);
			    _r1 = maybe_push_res_to_seq (&tem_op, NULL);
			    if (!_r1) goto next_after_fail2371;
			    res_op->ops[2] = _r1;
			  }
			  res_op->resimplify (lseq, valueize);
			  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1023, __FILE__, __LINE__, true);
			  return true;
			}
next_after_fail2371:;
		      }
		  }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  switch (TREE_CODE (_p1))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p1))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case VEC_COND_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  tree _q32 = gimple_assign_rhs3 (_a1);
		  _q32 = do_valueize (valueize, _q32);
		  {
		    tree captures[5] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _q32 };
		    if (VECTOR_TYPE_P (type)
 && (TREE_CODE_CLASS (ROUND_MOD_EXPR) != tcc_comparison
 || types_match (type, TREE_TYPE (captures[3]))
 || expand_vec_cond_expr_p (type, TREE_TYPE (captures[2]))
 || (optimize_vectors_before_lowering_p ()
 && !expand_vec_cond_expr_p (TREE_TYPE (captures[3]), TREE_TYPE (captures[2]))))
)
		      {
			gimple_seq *lseq = seq;
			if (lseq
			    && (!single_use (captures[1])))
			  lseq = NULL;
			if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2372;
			{
			  res_op->set_op (VEC_COND_EXPR, type, 3);
			  res_op->ops[0] = captures[2];
			  {
			    tree _o1[2], _r1;
			    _o1[0] = captures[0];
			    _o1[1] = captures[3];
			    gimple_match_op tem_op (res_op->cond.any_else (), ROUND_MOD_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
			    tem_op.resimplify (NULL, valueize);
			    _r1 = maybe_push_res_to_seq (&tem_op, NULL);
			    if (!_r1) goto next_after_fail2372;
			    res_op->ops[1] = _r1;
			  }
			  {
			    tree _o1[2], _r1;
			    _o1[0] = captures[0];
			    _o1[1] = captures[4];
			    gimple_match_op tem_op (res_op->cond.any_else (), ROUND_MOD_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
			    tem_op.resimplify (NULL, valueize);
			    _r1 = maybe_push_res_to_seq (&tem_op, NULL);
			    if (!_r1) goto next_after_fail2372;
			    res_op->ops[2] = _r1;
			  }
			  res_op->resimplify (lseq, valueize);
			  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1024, __FILE__, __LINE__, true);
			  return true;
			}
next_after_fail2372:;
		      }
		  }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  return false;
}

bool
gimple_simplify_LSHIFT_EXPR (gimple_match_op *res_op, gimple_seq *seq,
                 tree (*valueize)(tree) ATTRIBUTE_UNUSED,
                 code_helper ARG_UNUSED (code), tree ARG_UNUSED (type), tree _p0, tree _p1)
{
  const bool debug_dump = dump_file && (dump_flags & TDF_FOLDING);
  switch (TREE_CODE (_p1))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p1))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case TRUNC_MOD_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  {
		    tree _q31_pops[1];
		    if (gimple_power_of_two_cand (_q31, _q31_pops, valueize))
		      {
			tree _q50 = _q31_pops[0];
			{
			  tree captures[4] ATTRIBUTE_UNUSED = { _p0, _q30, _q31, _q50 };
			  if (gimple_simplify_397 (res_op, seq, valueize, type, captures, LSHIFT_EXPR, TRUNC_MOD_EXPR))
			    return true;
			}
		      }
		  }
	          break;
	        }
	      case FLOOR_MOD_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  {
		    tree _q31_pops[1];
		    if (gimple_power_of_two_cand (_q31, _q31_pops, valueize))
		      {
			tree _q50 = _q31_pops[0];
			{
			  tree captures[4] ATTRIBUTE_UNUSED = { _p0, _q30, _q31, _q50 };
			  if (gimple_simplify_397 (res_op, seq, valueize, type, captures, LSHIFT_EXPR, FLOOR_MOD_EXPR))
			    return true;
			}
		      }
		  }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
if (uniform_integer_cst_p (_p1))
  {
    {
      tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
      if (gimple_simplify_398 (res_op, seq, valueize, type, captures, LSHIFT_EXPR))
        return true;
    }
  }
  switch (TREE_CODE (_p0))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p0))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      CASE_CONVERT:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  switch (TREE_CODE (_q20))
		    {
		    case SSA_NAME:
		      if (gimple *_d2 = get_def (valueize, _q20))
		        {
			  if (gassign *_a2 = dyn_cast <gassign *> (_d2))
			    switch (gimple_assign_rhs_code (_a2))
			      {
			      case LT_EXPR:
			        {
				  tree _q30 = gimple_assign_rhs1 (_a2);
				  _q30 = do_valueize (valueize, _q30);
				  tree _q31 = gimple_assign_rhs2 (_a2);
				  _q31 = do_valueize (valueize, _q31);
				  if (integer_zerop (_q31))
				    {
				      switch (TREE_CODE (_p1))
				        {
					case INTEGER_CST:
					  {
					    {
					      tree captures[3] ATTRIBUTE_UNUSED = { _q30, _q31, _p1 };
					      if (TYPE_SIGN (TREE_TYPE (captures[0])) == SIGNED
 && wi::eq_p (wi::to_wide (captures[2]), TYPE_PRECISION (TREE_TYPE (captures[0])) - 1)
)
						{
						  {
 wide_int wone = wi::one (TYPE_PRECISION (type));
						      gimple_seq *lseq = seq;
						      if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2377;
						      {
							res_op->set_op (BIT_AND_EXPR, type, 2);
							{
							  tree _o1[1], _r1;
							  _o1[0] = captures[0];
							  if (type != TREE_TYPE (_o1[0])
							      && !useless_type_conversion_p (type, TREE_TYPE (_o1[0])))
							    {
							      gimple_match_op tem_op (res_op->cond.any_else (), NOP_EXPR, type, _o1[0]);
							      tem_op.resimplify (lseq, valueize);
							      _r1 = maybe_push_res_to_seq (&tem_op, lseq);
							      if (!_r1) goto next_after_fail2377;
							    }
							  else
							    _r1 = _o1[0];
							  res_op->ops[0] = _r1;
							}
							res_op->ops[1] =  wide_int_to_tree (type,
 wi::lshift (wone, wi::to_wide (captures[2])));
							res_op->resimplify (lseq, valueize);
							if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1136, __FILE__, __LINE__, true);
							return true;
						      }
next_after_fail2377:;
						  }
						}
					    }
					    break;
					  }
				        default:;
				        }
				    }
			          break;
			        }
			      CASE_CONVERT:
			        {
				  tree _q30 = gimple_assign_rhs1 (_a2);
				  _q30 = do_valueize (valueize, _q30);
				  switch (TREE_CODE (_q30))
				    {
				    case SSA_NAME:
				      if (gimple *_d3 = get_def (valueize, _q30))
				        {
					  if (gassign *_a3 = dyn_cast <gassign *> (_d3))
					    switch (gimple_assign_rhs_code (_a3))
					      {
					      case RSHIFT_EXPR:
					        {
						  tree _q40 = gimple_assign_rhs1 (_a3);
						  _q40 = do_valueize (valueize, _q40);
						  tree _q41 = gimple_assign_rhs2 (_a3);
						  _q41 = do_valueize (valueize, _q41);
						  switch (TREE_CODE (_q41))
						    {
						    case INTEGER_CST:
						      {
							if ((_p1 == _q41 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q41, 0) && types_match (_p1, _q41)))
							  {
							    {
							      tree captures[3] ATTRIBUTE_UNUSED = { _q20, _q40, _q41 };
							      if (wi::ltu_p (wi::to_wide (captures[2]), element_precision (type))
 && INTEGRAL_TYPE_P (type)
 && INTEGRAL_TYPE_P (TREE_TYPE (captures[0]))
 && INTEGRAL_TYPE_P (TREE_TYPE (captures[1]))
 && TYPE_PRECISION (type) == TYPE_PRECISION (TREE_TYPE (captures[1]))
 && (TYPE_PRECISION (TREE_TYPE (captures[0])) >= TYPE_PRECISION (type)
 || wi::geu_p (wi::to_wide (captures[2]),
 TYPE_PRECISION (type)
 - TYPE_PRECISION (TREE_TYPE (captures[0]))))
)
								{
								  gimple_seq *lseq = seq;
								  if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2378;
								  {
								    res_op->set_op (BIT_AND_EXPR, type, 2);
								    {
								      tree _o1[1], _r1;
								      _o1[0] = captures[1];
								      if (type != TREE_TYPE (_o1[0])
								          && !useless_type_conversion_p (type, TREE_TYPE (_o1[0])))
									{
									  gimple_match_op tem_op (res_op->cond.any_else (), NOP_EXPR, type, _o1[0]);
									  tem_op.resimplify (lseq, valueize);
									  _r1 = maybe_push_res_to_seq (&tem_op, lseq);
									  if (!_r1) goto next_after_fail2378;
								        }
								      else
								        _r1 = _o1[0];
								      res_op->ops[0] = _r1;
								    }
								    {
								      tree _o1[2], _r1;
								      _o1[0] =  build_minus_one_cst (type);
								      _o1[1] = captures[2];
								      gimple_match_op tem_op (res_op->cond.any_else (), LSHIFT_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
								      tem_op.resimplify (lseq, valueize);
								      _r1 = maybe_push_res_to_seq (&tem_op, lseq);
								      if (!_r1) goto next_after_fail2378;
								      res_op->ops[1] = _r1;
								    }
								    res_op->resimplify (lseq, valueize);
								    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1137, __FILE__, __LINE__, true);
								    return true;
								  }
next_after_fail2378:;
								}
							    }
							  }
						        break;
						      }
						    default:;
						    }
					          break;
					        }
					      default:;
					      }
				        }
				      break;
				    default:;
				    }
			          break;
			        }
			      case RSHIFT_EXPR:
			        {
				  tree _q30 = gimple_assign_rhs1 (_a2);
				  _q30 = do_valueize (valueize, _q30);
				  tree _q31 = gimple_assign_rhs2 (_a2);
				  _q31 = do_valueize (valueize, _q31);
				  if (gimple_with_possible_nonzero_bits (_q30, valueize))
				    {
				      switch (TREE_CODE (_q31))
				        {
					case INTEGER_CST:
					  {
					    switch (TREE_CODE (_p1))
					      {
					      case INTEGER_CST:
					        {
						  {
						    tree captures[3] ATTRIBUTE_UNUSED = { _q30, _q31, _p1 };
						    if (gimple_simplify_399 (res_op, seq, valueize, type, captures))
						      return true;
						  }
					          break;
					        }
					      default:;
					      }
					    break;
					  }
				        default:;
				        }
				    }
			          break;
			        }
			      default:;
			      }
		        }
		      break;
		    default:;
		    }
	          break;
	        }
	      case RSHIFT_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  switch (TREE_CODE (_q21))
		    {
		    case INTEGER_CST:
		      {
			if ((_p1 == _q21 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q21, 0) && types_match (_p1, _q21)))
			  {
			    {
			      tree captures[2] ATTRIBUTE_UNUSED = { _q20, _q21 };
			      if (gimple_simplify_400 (res_op, seq, valueize, type, captures))
			        return true;
			    }
			  }
		        break;
		      }
		    default:;
		    }
		  if (gimple_with_possible_nonzero_bits (_q20, valueize))
		    {
		      switch (TREE_CODE (_q21))
		        {
			case INTEGER_CST:
			  {
			    switch (TREE_CODE (_p1))
			      {
			      case INTEGER_CST:
			        {
				  {
				    tree captures[3] ATTRIBUTE_UNUSED = { _q20, _q21, _p1 };
				    if (gimple_simplify_399 (res_op, seq, valueize, type, captures))
				      return true;
				  }
			          break;
			        }
			      default:;
			      }
			    break;
			  }
		        default:;
		        }
		    }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
{
  tree _p0_pops[1];
  if (gimple_nop_convert (_p0, _p0_pops, valueize))
    {
      tree _q20 = _p0_pops[0];
      switch (TREE_CODE (_q20))
        {
	case SSA_NAME:
	  if (gimple *_d1 = get_def (valueize, _q20))
	    {
	      if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	        switch (gimple_assign_rhs_code (_a1))
		  {
		  case RSHIFT_EXPR:
		    {
		      tree _q30 = gimple_assign_rhs1 (_a1);
		      _q30 = do_valueize (valueize, _q30);
		      tree _q31 = gimple_assign_rhs2 (_a1);
		      _q31 = do_valueize (valueize, _q31);
		      switch (TREE_CODE (_q31))
		        {
			case INTEGER_CST:
			  {
			    if ((_p1 == _q31 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q31, 0) && types_match (_p1, _q31)))
			      {
				{
				  tree captures[2] ATTRIBUTE_UNUSED = { _q30, _q31 };
				  if (gimple_simplify_400 (res_op, seq, valueize, type, captures))
				    return true;
				}
			      }
			    break;
			  }
		        default:;
		        }
		      break;
		    }
		  default:;
		  }
	    }
	  break;
        default:;
        }
    }
}
if (integer_onep (_p0))
  {
    switch (TREE_CODE (_p1))
      {
      case SSA_NAME:
        if (gimple *_d1 = get_def (valueize, _p1))
          {
	    if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	      switch (gimple_assign_rhs_code (_a1))
		{
		case MINUS_EXPR:
		  {
		    tree _q30 = gimple_assign_rhs1 (_a1);
		    _q30 = do_valueize (valueize, _q30);
		    tree _q31 = gimple_assign_rhs2 (_a1);
		    _q31 = do_valueize (valueize, _q31);
		    switch (TREE_CODE (_q30))
		      {
		      case INTEGER_CST:
		        {
			  {
			    tree captures[4] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31 };
			    if (INTEGRAL_TYPE_P (type)
 && wi::eq_p (wi::to_wide (captures[2]), TYPE_PRECISION (type) - 1)
 && single_use (captures[1])
)
			      {
				if (TYPE_UNSIGNED (type)
)
				  {
				    gimple_seq *lseq = seq;
				    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2379;
				    {
				      res_op->set_op (RSHIFT_EXPR, type, 2);
				      {
					tree _o1[2], _r1;
					_o1[0] = captures[0];
					_o1[1] = captures[2];
					gimple_match_op tem_op (res_op->cond.any_else (), LSHIFT_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
					tem_op.resimplify (lseq, valueize);
					_r1 = maybe_push_res_to_seq (&tem_op, lseq);
					if (!_r1) goto next_after_fail2379;
					res_op->ops[0] = _r1;
				      }
				      res_op->ops[1] = captures[3];
				      res_op->resimplify (lseq, valueize);
				      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1138, __FILE__, __LINE__, true);
				      return true;
				    }
next_after_fail2379:;
				  }
				else
				  {
				    {
 tree utype = unsigned_type_for (type);
					gimple_seq *lseq = seq;
					if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2380;
					{
					  res_op->set_op (NOP_EXPR, type, 1);
					  {
					    tree _o1[2], _r1;
					    {
					      tree _o2[2], _r2;
					      {
						tree _o3[1], _r3;
						_o3[0] = captures[0];
						if (utype != TREE_TYPE (_o3[0])
						    && !useless_type_conversion_p (utype, TREE_TYPE (_o3[0])))
						  {
						    gimple_match_op tem_op (res_op->cond.any_else (), NOP_EXPR, utype, _o3[0]);
						    tem_op.resimplify (lseq, valueize);
						    _r3 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r3) goto next_after_fail2380;
						  }
						else
						  _r3 = _o3[0];
						_o2[0] = _r3;
					      }
					      _o2[1] = captures[2];
					      gimple_match_op tem_op (res_op->cond.any_else (), LSHIFT_EXPR, TREE_TYPE (_o2[0]), _o2[0], _o2[1]);
					      tem_op.resimplify (lseq, valueize);
					      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
					      if (!_r2) goto next_after_fail2380;
					      _o1[0] = _r2;
					    }
					    _o1[1] = captures[3];
					    gimple_match_op tem_op (res_op->cond.any_else (), RSHIFT_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
					    tem_op.resimplify (lseq, valueize);
					    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
					    if (!_r1) goto next_after_fail2380;
					    res_op->ops[0] = _r1;
					  }
					  res_op->resimplify (lseq, valueize);
					  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1139, __FILE__, __LINE__, true);
					  return true;
					}
next_after_fail2380:;
				    }
				  }
			      }
			  }
		          break;
		        }
		      default:;
		      }
		    break;
		  }
		default:;
		}
          }
        break;
      default:;
      }
  }
  if (integer_zerop (_p1))
    {
      {
	tree captures[1] ATTRIBUTE_UNUSED = { _p0 };
	if (gimple_simplify_401 (res_op, seq, valueize, type, captures, LSHIFT_EXPR))
	  return true;
      }
    }
  if (integer_zerop (_p0))
    {
      {
	tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
	if (gimple_simplify_402 (res_op, seq, valueize, type, captures, LSHIFT_EXPR))
	  return true;
      }
    }
  switch (TREE_CODE (_p1))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p1))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case CONSTRUCTOR:
	        {
		  {
		    tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
		    if (gimple_simplify_404 (res_op, seq, valueize, type, captures, LSHIFT_EXPR))
		      return true;
		  }
	          break;
	        }
	      default:;
	      }
        }
	{
	  {
	    tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
	    if (gimple_simplify_405 (res_op, seq, valueize, type, captures, LSHIFT_EXPR))
	      return true;
	  }
	}
      break;
    case VECTOR_CST:
      {
	{
	  tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
	  if (gimple_simplify_403 (res_op, seq, valueize, type, captures, LSHIFT_EXPR))
	    return true;
	}
        break;
      }
    default:;
    }
  switch (TREE_CODE (_p0))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p0))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case LSHIFT_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  switch (TREE_CODE (_q21))
		    {
		    case INTEGER_CST:
		      {
			switch (TREE_CODE (_p1))
			  {
			  case INTEGER_CST:
			    {
			      {
				tree captures[3] ATTRIBUTE_UNUSED = { _q20, _q21, _p1 };
				if (gimple_simplify_406 (res_op, seq, valueize, type, captures, LSHIFT_EXPR))
				  return true;
			      }
			      break;
			    }
		          default:;
		          }
		        break;
		      }
		    default:;
		    }
	          break;
	        }
	      CASE_CONVERT:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  switch (TREE_CODE (_q20))
		    {
		    case SSA_NAME:
		      if (gimple *_d2 = get_def (valueize, _q20))
		        {
			  if (gassign *_a2 = dyn_cast <gassign *> (_d2))
			    switch (gimple_assign_rhs_code (_a2))
			      {
			      case BIT_AND_EXPR:
			        {
				  tree _q30 = gimple_assign_rhs1 (_a2);
				  _q30 = do_valueize (valueize, _q30);
				  tree _q31 = gimple_assign_rhs2 (_a2);
				  _q31 = do_valueize (valueize, _q31);
				  if (tree_swap_operands_p (_q30, _q31))
				    std::swap (_q30, _q31);
				  switch (TREE_CODE (_q31))
				    {
				    case INTEGER_CST:
				      {
					switch (TREE_CODE (_p1))
					  {
					  case INTEGER_CST:
					    {
					      {
						tree captures[5] ATTRIBUTE_UNUSED = { _p0, _q20, _q30, _q31, _p1 };
						if (gimple_simplify_407 (res_op, seq, valueize, type, captures, BIT_AND_EXPR, LSHIFT_EXPR))
						  return true;
					      }
					      break;
					    }
				          default:;
				          }
				        break;
				      }
				    default:;
				    }
			          break;
			        }
			      case BIT_XOR_EXPR:
			        {
				  tree _q30 = gimple_assign_rhs1 (_a2);
				  _q30 = do_valueize (valueize, _q30);
				  tree _q31 = gimple_assign_rhs2 (_a2);
				  _q31 = do_valueize (valueize, _q31);
				  if (tree_swap_operands_p (_q30, _q31))
				    std::swap (_q30, _q31);
				  switch (TREE_CODE (_q31))
				    {
				    case INTEGER_CST:
				      {
					switch (TREE_CODE (_p1))
					  {
					  case INTEGER_CST:
					    {
					      {
						tree captures[5] ATTRIBUTE_UNUSED = { _p0, _q20, _q30, _q31, _p1 };
						if (gimple_simplify_407 (res_op, seq, valueize, type, captures, BIT_XOR_EXPR, LSHIFT_EXPR))
						  return true;
					      }
					      break;
					    }
				          default:;
				          }
				        break;
				      }
				    default:;
				    }
			          break;
			        }
			      case BIT_IOR_EXPR:
			        {
				  tree _q30 = gimple_assign_rhs1 (_a2);
				  _q30 = do_valueize (valueize, _q30);
				  tree _q31 = gimple_assign_rhs2 (_a2);
				  _q31 = do_valueize (valueize, _q31);
				  if (tree_swap_operands_p (_q30, _q31))
				    std::swap (_q30, _q31);
				  switch (TREE_CODE (_q31))
				    {
				    case INTEGER_CST:
				      {
					switch (TREE_CODE (_p1))
					  {
					  case INTEGER_CST:
					    {
					      {
						tree captures[5] ATTRIBUTE_UNUSED = { _p0, _q20, _q30, _q31, _p1 };
						if (gimple_simplify_407 (res_op, seq, valueize, type, captures, BIT_IOR_EXPR, LSHIFT_EXPR))
						  return true;
					      }
					      break;
					    }
				          default:;
				          }
				        break;
				      }
				    default:;
				    }
			          break;
			        }
			      default:;
			      }
		        }
		      break;
		    default:;
		    }
	          break;
	        }
	      case BIT_AND_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  if (tree_swap_operands_p (_q20, _q21))
		    std::swap (_q20, _q21);
		  switch (TREE_CODE (_q21))
		    {
		    case INTEGER_CST:
		      {
			switch (TREE_CODE (_p1))
			  {
			  case INTEGER_CST:
			    {
			      {
				tree captures[5] ATTRIBUTE_UNUSED = { _p0, _p0, _q20, _q21, _p1 };
				if (gimple_simplify_408 (res_op, seq, valueize, type, captures, BIT_AND_EXPR, LSHIFT_EXPR))
				  return true;
			      }
			      break;
			    }
		          default:;
		          }
		        break;
		      }
		    default:;
		    }
	          break;
	        }
	      case BIT_XOR_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  if (tree_swap_operands_p (_q20, _q21))
		    std::swap (_q20, _q21);
		  switch (TREE_CODE (_q21))
		    {
		    case INTEGER_CST:
		      {
			switch (TREE_CODE (_p1))
			  {
			  case INTEGER_CST:
			    {
			      {
				tree captures[5] ATTRIBUTE_UNUSED = { _p0, _p0, _q20, _q21, _p1 };
				if (gimple_simplify_408 (res_op, seq, valueize, type, captures, BIT_XOR_EXPR, LSHIFT_EXPR))
				  return true;
			      }
			      break;
			    }
		          default:;
		          }
		        break;
		      }
		    default:;
		    }
	          break;
	        }
	      case BIT_IOR_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  if (tree_swap_operands_p (_q20, _q21))
		    std::swap (_q20, _q21);
		  switch (TREE_CODE (_q21))
		    {
		    case INTEGER_CST:
		      {
			switch (TREE_CODE (_p1))
			  {
			  case INTEGER_CST:
			    {
			      {
				tree captures[5] ATTRIBUTE_UNUSED = { _p0, _p0, _q20, _q21, _p1 };
				if (gimple_simplify_408 (res_op, seq, valueize, type, captures, BIT_IOR_EXPR, LSHIFT_EXPR))
				  return true;
			      }
			      break;
			    }
		          default:;
		          }
		        break;
		      }
		    default:;
		    }
	          break;
	        }
	      case VEC_COND_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  tree _q22 = gimple_assign_rhs3 (_a1);
		  _q22 = do_valueize (valueize, _q22);
		  switch (TREE_CODE (_p1))
		    {
		    case SSA_NAME:
		      if (gimple *_d2 = get_def (valueize, _p1))
		        {
			  if (gassign *_a2 = dyn_cast <gassign *> (_d2))
			    switch (gimple_assign_rhs_code (_a2))
			      {
			      case VEC_COND_EXPR:
			        {
				  tree _q60 = gimple_assign_rhs1 (_a2);
				  _q60 = do_valueize (valueize, _q60);
				  tree _q61 = gimple_assign_rhs2 (_a2);
				  _q61 = do_valueize (valueize, _q61);
				  tree _q62 = gimple_assign_rhs3 (_a2);
				  _q62 = do_valueize (valueize, _q62);
				  if ((_q60 == _q20 && ! TREE_SIDE_EFFECTS (_q60)) || (operand_equal_p (_q60, _q20, 0) && types_match (_q60, _q20)))
				    {
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _q20, _q21, _q22, _p1, _q61, _q62 };
					if (VECTOR_TYPE_P (type)
 && (TREE_CODE_CLASS (LSHIFT_EXPR) != tcc_comparison
 || types_match (type, TREE_TYPE (captures[2]))
 || expand_vec_cond_expr_p (type, TREE_TYPE (captures[1]))
 || (optimize_vectors_before_lowering_p ()
 && !expand_vec_cond_expr_p (TREE_TYPE (captures[2]), TREE_TYPE (captures[1]))))
)
					  {
					    gimple_seq *lseq = seq;
					    if (lseq
					        && (!single_use (captures[0])
					            || !single_use (captures[4])))
					      lseq = NULL;
					    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2381;
					    {
					      res_op->set_op (VEC_COND_EXPR, type, 3);
					      res_op->ops[0] = captures[1];
					      {
						tree _o1[2], _r1;
						_o1[0] = captures[2];
						_o1[1] = captures[5];
						gimple_match_op tem_op (res_op->cond.any_else (), LSHIFT_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
						tem_op.resimplify (NULL, valueize);
						_r1 = maybe_push_res_to_seq (&tem_op, NULL);
						if (!_r1) goto next_after_fail2381;
						res_op->ops[1] = _r1;
					      }
					      {
						tree _o1[2], _r1;
						_o1[0] = captures[3];
						_o1[1] = captures[6];
						gimple_match_op tem_op (res_op->cond.any_else (), LSHIFT_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
						tem_op.resimplify (NULL, valueize);
						_r1 = maybe_push_res_to_seq (&tem_op, NULL);
						if (!_r1) goto next_after_fail2381;
						res_op->ops[2] = _r1;
					      }
					      res_op->resimplify (lseq, valueize);
					      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1022, __FILE__, __LINE__, true);
					      return true;
					    }
next_after_fail2381:;
					  }
				      }
				    }
			          break;
			        }
			      default:;
			      }
		        }
		      break;
		    default:;
		    }
		  {
		    tree captures[5] ATTRIBUTE_UNUSED = { _p0, _q20, _q21, _q22, _p1 };
		    if (VECTOR_TYPE_P (type)
 && (TREE_CODE_CLASS (LSHIFT_EXPR) != tcc_comparison
 || types_match (type, TREE_TYPE (captures[2]))
 || expand_vec_cond_expr_p (type, TREE_TYPE (captures[1]))
 || (optimize_vectors_before_lowering_p ()
 && !expand_vec_cond_expr_p (TREE_TYPE (captures[2]), TREE_TYPE (captures[1]))))
)
		      {
			gimple_seq *lseq = seq;
			if (lseq
			    && (!single_use (captures[0])))
			  lseq = NULL;
			if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2382;
			{
			  res_op->set_op (VEC_COND_EXPR, type, 3);
			  res_op->ops[0] = captures[1];
			  {
			    tree _o1[2], _r1;
			    _o1[0] = captures[2];
			    _o1[1] = captures[4];
			    gimple_match_op tem_op (res_op->cond.any_else (), LSHIFT_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
			    tem_op.resimplify (NULL, valueize);
			    _r1 = maybe_push_res_to_seq (&tem_op, NULL);
			    if (!_r1) goto next_after_fail2382;
			    res_op->ops[1] = _r1;
			  }
			  {
			    tree _o1[2], _r1;
			    _o1[0] = captures[3];
			    _o1[1] = captures[4];
			    gimple_match_op tem_op (res_op->cond.any_else (), LSHIFT_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
			    tem_op.resimplify (NULL, valueize);
			    _r1 = maybe_push_res_to_seq (&tem_op, NULL);
			    if (!_r1) goto next_after_fail2382;
			    res_op->ops[2] = _r1;
			  }
			  res_op->resimplify (lseq, valueize);
			  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1023, __FILE__, __LINE__, true);
			  return true;
			}
next_after_fail2382:;
		      }
		  }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  switch (TREE_CODE (_p1))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p1))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case VEC_COND_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  tree _q32 = gimple_assign_rhs3 (_a1);
		  _q32 = do_valueize (valueize, _q32);
		  {
		    tree captures[5] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _q32 };
		    if (VECTOR_TYPE_P (type)
 && (TREE_CODE_CLASS (LSHIFT_EXPR) != tcc_comparison
 || types_match (type, TREE_TYPE (captures[3]))
 || expand_vec_cond_expr_p (type, TREE_TYPE (captures[2]))
 || (optimize_vectors_before_lowering_p ()
 && !expand_vec_cond_expr_p (TREE_TYPE (captures[3]), TREE_TYPE (captures[2]))))
)
		      {
			gimple_seq *lseq = seq;
			if (lseq
			    && (!single_use (captures[1])))
			  lseq = NULL;
			if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2383;
			{
			  res_op->set_op (VEC_COND_EXPR, type, 3);
			  res_op->ops[0] = captures[2];
			  {
			    tree _o1[2], _r1;
			    _o1[0] = captures[0];
			    _o1[1] = captures[3];
			    gimple_match_op tem_op (res_op->cond.any_else (), LSHIFT_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
			    tem_op.resimplify (NULL, valueize);
			    _r1 = maybe_push_res_to_seq (&tem_op, NULL);
			    if (!_r1) goto next_after_fail2383;
			    res_op->ops[1] = _r1;
			  }
			  {
			    tree _o1[2], _r1;
			    _o1[0] = captures[0];
			    _o1[1] = captures[4];
			    gimple_match_op tem_op (res_op->cond.any_else (), LSHIFT_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
			    tem_op.resimplify (NULL, valueize);
			    _r1 = maybe_push_res_to_seq (&tem_op, NULL);
			    if (!_r1) goto next_after_fail2383;
			    res_op->ops[2] = _r1;
			  }
			  res_op->resimplify (lseq, valueize);
			  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1024, __FILE__, __LINE__, true);
			  return true;
			}
next_after_fail2383:;
		      }
		  }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  switch (TREE_CODE (_p0))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p0))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case VEC_PERM_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  tree _q22 = gimple_assign_rhs3 (_a1);
		  _q22 = do_valueize (valueize, _q22);
		  if ((_q21 == _q20 && ! TREE_SIDE_EFFECTS (_q21)) || (operand_equal_p (_q21, _q20, 0) && types_match (_q21, _q20)))
		    {
		      switch (TREE_CODE (_p1))
		        {
			case SSA_NAME:
			  if (gimple *_d2 = get_def (valueize, _p1))
			    {
			      if (gassign *_a2 = dyn_cast <gassign *> (_d2))
			        switch (gimple_assign_rhs_code (_a2))
				  {
				  case VEC_PERM_EXPR:
				    {
				      tree _q60 = gimple_assign_rhs1 (_a2);
				      _q60 = do_valueize (valueize, _q60);
				      tree _q61 = gimple_assign_rhs2 (_a2);
				      _q61 = do_valueize (valueize, _q61);
				      tree _q62 = gimple_assign_rhs3 (_a2);
				      _q62 = do_valueize (valueize, _q62);
				      if ((_q61 == _q60 && ! TREE_SIDE_EFFECTS (_q61)) || (operand_equal_p (_q61, _q60, 0) && types_match (_q61, _q60)))
					{
					  if ((_q62 == _q22 && ! TREE_SIDE_EFFECTS (_q62)) || (operand_equal_p (_q62, _q22, 0) && types_match (_q62, _q22)))
					    {
					      {
						tree captures[4] ATTRIBUTE_UNUSED = { _q20, _q22, _q60 };
						if (VECTOR_INTEGER_TYPE_P (type)
)
						  {
						    gimple_seq *lseq = seq;
						    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2384;
						    {
						      res_op->set_op (VEC_PERM_EXPR, type, 3);
						      {
							tree _o1[2], _r1;
							_o1[0] = captures[0];
							_o1[1] = captures[2];
							gimple_match_op tem_op (res_op->cond.any_else (), LSHIFT_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
							tem_op.resimplify (lseq, valueize);
							_r1 = maybe_push_res_to_seq (&tem_op, lseq);
							if (!_r1) goto next_after_fail2384;
							captures[3] = _r1;
						      }
						      res_op->ops[0] = captures[3];
						      res_op->ops[1] = captures[3];
						      res_op->ops[2] = captures[1];
						      res_op->resimplify (lseq, valueize);
						      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1025, __FILE__, __LINE__, true);
						      return true;
						    }
next_after_fail2384:;
						  }
					      }
					    }
				        }
				      break;
				    }
				  default:;
				  }
			    }
			  break;
		        default:;
		        }
		    }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  return false;
}

bool
gimple_simplify_CFN_POW (gimple_match_op *res_op, gimple_seq *seq,
                 tree (*valueize)(tree) ATTRIBUTE_UNUSED,
                 code_helper ARG_UNUSED (code), tree ARG_UNUSED (type), tree _p0, tree _p1)
{
  const bool debug_dump = dump_file && (dump_flags & TDF_FOLDING);
  switch (TREE_CODE (_p0))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p0))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case NEGATE_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  switch (TREE_CODE (_p1))
		    {
		    case REAL_CST:
		      {
			{
			  tree captures[2] ATTRIBUTE_UNUSED = { _q20, _p1 };
			  const combined_fn pows = CFN_POW;
			  {
 HOST_WIDE_INT n;
			      if (real_isinteger (&TREE_REAL_CST (captures[1]), &n) && (n & 1) == 0
)
				{
				  gimple_seq *lseq = seq;
				  if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2440;
				  {
				    res_op->set_op (pows, type, 2);
				    res_op->ops[0] = captures[0];
				    res_op->ops[1] = captures[1];
				    res_op->resimplify (lseq, valueize);
				    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1145, __FILE__, __LINE__, true);
				    return true;
				  }
next_after_fail2440:;
				}
			  }
			}
		        break;
		      }
		    default:;
		    }
	          break;
	        }
	      case ABS_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  switch (TREE_CODE (_p1))
		    {
		    case REAL_CST:
		      {
			{
			  tree captures[2] ATTRIBUTE_UNUSED = { _q20, _p1 };
			  const combined_fn pows = CFN_POW;
			  {
 HOST_WIDE_INT n;
			      if (real_isinteger (&TREE_REAL_CST (captures[1]), &n) && (n & 1) == 0
)
				{
				  gimple_seq *lseq = seq;
				  if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2441;
				  {
				    res_op->set_op (pows, type, 2);
				    res_op->ops[0] = captures[0];
				    res_op->ops[1] = captures[1];
				    res_op->resimplify (lseq, valueize);
				    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1145, __FILE__, __LINE__, true);
				    return true;
				  }
next_after_fail2441:;
				}
			  }
			}
		        break;
		      }
		    default:;
		    }
	          break;
	        }
	      case RDIV_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  if (real_onep (_q20))
		    {
		      {
			tree captures[4] ATTRIBUTE_UNUSED = { _p0, _q20, _q21, _p1 };
			if (gimple_simplify_428 (res_op, seq, valueize, type, captures, CFN_POW))
			  return true;
		      }
		    }
	          break;
	        }
	      default:;
	      }
	  else if (gcall *_c1 = dyn_cast <gcall *> (_d1))
	    switch (gimple_call_combined_fn (_c1))
	      {
	      case CFN_EXP:
	        if (gimple_call_num_args (_c1) == 1)
	          {
		    tree _q20 = gimple_call_arg (_c1, 0);
		    _q20 = do_valueize (valueize, _q20);
		    {
		      tree captures[2] ATTRIBUTE_UNUSED = { _q20, _p1 };
		      if (flag_unsafe_math_optimizations
)
			{
			  gimple_seq *lseq = seq;
			  if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2442;
			  {
			    res_op->set_op (CFN_EXP, type, 1);
			    {
			      tree _o1[2], _r1;
			      _o1[0] = captures[0];
			      _o1[1] = captures[1];
			      gimple_match_op tem_op (res_op->cond.any_else (), MULT_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
			      tem_op.resimplify (lseq, valueize);
			      _r1 = maybe_push_res_to_seq (&tem_op, lseq);
			      if (!_r1) goto next_after_fail2442;
			      res_op->ops[0] = _r1;
			    }
			    res_op->resimplify (lseq, valueize);
			    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1147, __FILE__, __LINE__, true);
			    return true;
			  }
next_after_fail2442:;
			}
		    }
	          }
	        break;
	      case CFN_POW:
	        if (gimple_call_num_args (_c1) == 2)
	          {
		    tree _q20 = gimple_call_arg (_c1, 0);
		    _q20 = do_valueize (valueize, _q20);
		    tree _q21 = gimple_call_arg (_c1, 1);
		    _q21 = do_valueize (valueize, _q21);
		    if (tree_expr_nonnegative_p (_q20))
		      {
			{
			  tree captures[3] ATTRIBUTE_UNUSED = { _q20, _q21, _p1 };
			  if (flag_unsafe_math_optimizations && canonicalize_math_p ()
)
			    {
			      gimple_seq *lseq = seq;
			      if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2443;
			      {
				res_op->set_op (CFN_POW, type, 2);
				res_op->ops[0] = captures[0];
				{
				  tree _o1[2], _r1;
				  _o1[0] = captures[1];
				  _o1[1] = captures[2];
				  gimple_match_op tem_op (res_op->cond.any_else (), MULT_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
				  tem_op.resimplify (lseq, valueize);
				  _r1 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r1) goto next_after_fail2443;
				  res_op->ops[1] = _r1;
				}
				res_op->resimplify (lseq, valueize);
				if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1148, __FILE__, __LINE__, true);
				return true;
			      }
next_after_fail2443:;
			    }
			}
		      }
	          }
	        break;
	      case CFN_BUILT_IN_COPYSIGN:
	        if (gimple_call_num_args (_c1) == 2)
	          {
		    tree _q20 = gimple_call_arg (_c1, 0);
		    _q20 = do_valueize (valueize, _q20);
		    tree _q21 = gimple_call_arg (_c1, 1);
		    _q21 = do_valueize (valueize, _q21);
		    switch (TREE_CODE (_p1))
		      {
		      case REAL_CST:
		        {
			  {
			    tree captures[3] ATTRIBUTE_UNUSED = { _q20, _q21, _p1 };
			    if (gimple_simplify_427 (res_op, seq, valueize, type, captures, CFN_BUILT_IN_COPYSIGN, CFN_POW))
			      return true;
			  }
		          break;
		        }
		      default:;
		      }
	          }
	        break;
	      case CFN_EXP2:
	        if (gimple_call_num_args (_c1) == 1)
	          {
		    tree _q20 = gimple_call_arg (_c1, 0);
		    _q20 = do_valueize (valueize, _q20);
		    {
		      tree captures[2] ATTRIBUTE_UNUSED = { _q20, _p1 };
		      if (flag_unsafe_math_optimizations
)
			{
			  gimple_seq *lseq = seq;
			  if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2444;
			  {
			    res_op->set_op (CFN_EXP2, type, 1);
			    {
			      tree _o1[2], _r1;
			      _o1[0] = captures[0];
			      _o1[1] = captures[1];
			      gimple_match_op tem_op (res_op->cond.any_else (), MULT_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
			      tem_op.resimplify (lseq, valueize);
			      _r1 = maybe_push_res_to_seq (&tem_op, lseq);
			      if (!_r1) goto next_after_fail2444;
			      res_op->ops[0] = _r1;
			    }
			    res_op->resimplify (lseq, valueize);
			    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1147, __FILE__, __LINE__, true);
			    return true;
			  }
next_after_fail2444:;
			}
		    }
	          }
	        break;
	      case CFN_SQRT:
	        if (gimple_call_num_args (_c1) == 1)
	          {
		    tree _q20 = gimple_call_arg (_c1, 0);
		    _q20 = do_valueize (valueize, _q20);
		    {
		      tree captures[2] ATTRIBUTE_UNUSED = { _q20, _p1 };
		      if (flag_unsafe_math_optimizations && canonicalize_math_p ()
)
			{
			  gimple_seq *lseq = seq;
			  if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2445;
			  {
			    res_op->set_op (CFN_POW, type, 2);
			    res_op->ops[0] = captures[0];
			    {
			      tree _o1[2], _r1;
			      _o1[0] = captures[1];
			      _o1[1] =  build_real (type, dconsthalf);
			      gimple_match_op tem_op (res_op->cond.any_else (), MULT_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
			      tem_op.resimplify (lseq, valueize);
			      _r1 = maybe_push_res_to_seq (&tem_op, lseq);
			      if (!_r1) goto next_after_fail2445;
			      res_op->ops[1] = _r1;
			    }
			    res_op->resimplify (lseq, valueize);
			    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1146, __FILE__, __LINE__, true);
			    return true;
			  }
next_after_fail2445:;
			}
		    }
	          }
	        break;
	      case CFN_BUILT_IN_COPYSIGNF:
	        if (gimple_call_num_args (_c1) == 2)
	          {
		    tree _q20 = gimple_call_arg (_c1, 0);
		    _q20 = do_valueize (valueize, _q20);
		    tree _q21 = gimple_call_arg (_c1, 1);
		    _q21 = do_valueize (valueize, _q21);
		    switch (TREE_CODE (_p1))
		      {
		      case REAL_CST:
		        {
			  {
			    tree captures[3] ATTRIBUTE_UNUSED = { _q20, _q21, _p1 };
			    if (gimple_simplify_427 (res_op, seq, valueize, type, captures, CFN_BUILT_IN_COPYSIGNF, CFN_POW))
			      return true;
			  }
		          break;
		        }
		      default:;
		      }
	          }
	        break;
	      case CFN_BUILT_IN_COPYSIGNL:
	        if (gimple_call_num_args (_c1) == 2)
	          {
		    tree _q20 = gimple_call_arg (_c1, 0);
		    _q20 = do_valueize (valueize, _q20);
		    tree _q21 = gimple_call_arg (_c1, 1);
		    _q21 = do_valueize (valueize, _q21);
		    switch (TREE_CODE (_p1))
		      {
		      case REAL_CST:
		        {
			  {
			    tree captures[3] ATTRIBUTE_UNUSED = { _q20, _q21, _p1 };
			    if (gimple_simplify_427 (res_op, seq, valueize, type, captures, CFN_BUILT_IN_COPYSIGNL, CFN_POW))
			      return true;
			  }
		          break;
		        }
		      default:;
		      }
	          }
	        break;
	      case CFN_EXP10:
	        if (gimple_call_num_args (_c1) == 1)
	          {
		    tree _q20 = gimple_call_arg (_c1, 0);
		    _q20 = do_valueize (valueize, _q20);
		    {
		      tree captures[2] ATTRIBUTE_UNUSED = { _q20, _p1 };
		      if (flag_unsafe_math_optimizations
)
			{
			  gimple_seq *lseq = seq;
			  if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2446;
			  {
			    res_op->set_op (CFN_EXP10, type, 1);
			    {
			      tree _o1[2], _r1;
			      _o1[0] = captures[0];
			      _o1[1] = captures[1];
			      gimple_match_op tem_op (res_op->cond.any_else (), MULT_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
			      tem_op.resimplify (lseq, valueize);
			      _r1 = maybe_push_res_to_seq (&tem_op, lseq);
			      if (!_r1) goto next_after_fail2446;
			      res_op->ops[0] = _r1;
			    }
			    res_op->resimplify (lseq, valueize);
			    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1147, __FILE__, __LINE__, true);
			    return true;
			  }
next_after_fail2446:;
			}
		    }
	          }
	        break;
	      case CFN_COPYSIGN:
	        if (gimple_call_num_args (_c1) == 2)
	          {
		    tree _q20 = gimple_call_arg (_c1, 0);
		    _q20 = do_valueize (valueize, _q20);
		    tree _q21 = gimple_call_arg (_c1, 1);
		    _q21 = do_valueize (valueize, _q21);
		    switch (TREE_CODE (_p1))
		      {
		      case REAL_CST:
		        {
			  {
			    tree captures[3] ATTRIBUTE_UNUSED = { _q20, _q21, _p1 };
			    if (gimple_simplify_427 (res_op, seq, valueize, type, captures, CFN_COPYSIGN, CFN_POW))
			      return true;
			  }
		          break;
		        }
		      default:;
		      }
	          }
	        break;
	      default:;
	      }
        }
      break;
    case REAL_CST:
      {
	{
	  tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
	  if (gimple_simplify_430 (res_op, seq, valueize, type, captures, CFN_POW, CFN_EXP, CFN_LOG, CFN_EXP2, CFN_LOG2))
	    return true;
	}
        break;
      }
    default:;
    }
if (real_zerop (_p0))
  {
    {
      tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
      if (gimple_simplify_429 (res_op, seq, valueize, type, captures, CFN_POW))
        return true;
    }
  }
if (real_onep (_p0))
  {
    {
      tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
      if (gimple_simplify_431 (res_op, seq, valueize, type, captures, CFN_POW))
        return true;
    }
  }
  return false;
}

bool
gimple_simplify_CFN_BUILT_IN_HYPOT (gimple_match_op *res_op, gimple_seq *seq,
                 tree (*valueize)(tree) ATTRIBUTE_UNUSED,
                 code_helper ARG_UNUSED (code), tree ARG_UNUSED (type), tree _p0, tree _p1)
{
  const bool debug_dump = dump_file && (dump_flags & TDF_FOLDING);
  switch (TREE_CODE (_p0))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p0))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case NEGATE_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  {
		    tree captures[2] ATTRIBUTE_UNUSED = { _q20, _p1 };
		    const combined_fn hypots = CFN_BUILT_IN_HYPOT;
		    gimple_seq *lseq = seq;
		    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2487;
		    {
		      res_op->set_op (hypots, type, 2);
		      res_op->ops[0] = captures[0];
		      res_op->ops[1] = captures[1];
		      res_op->resimplify (lseq, valueize);
		      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1163, __FILE__, __LINE__, true);
		      return true;
		    }
next_after_fail2487:;
		  }
	          break;
	        }
	      case ABS_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  {
		    tree captures[2] ATTRIBUTE_UNUSED = { _q20, _p1 };
		    const combined_fn hypots = CFN_BUILT_IN_HYPOT;
		    gimple_seq *lseq = seq;
		    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2488;
		    {
		      res_op->set_op (hypots, type, 2);
		      res_op->ops[0] = captures[0];
		      res_op->ops[1] = captures[1];
		      res_op->resimplify (lseq, valueize);
		      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1163, __FILE__, __LINE__, true);
		      return true;
		    }
next_after_fail2488:;
		  }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  switch (TREE_CODE (_p1))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p1))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case NEGATE_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  {
		    tree captures[2] ATTRIBUTE_UNUSED = { _p0, _q30 };
		    const combined_fn hypots = CFN_BUILT_IN_HYPOT;
		    gimple_seq *lseq = seq;
		    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2489;
		    {
		      res_op->set_op (hypots, type, 2);
		      res_op->ops[0] = captures[0];
		      res_op->ops[1] = captures[1];
		      res_op->resimplify (lseq, valueize);
		      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1164, __FILE__, __LINE__, true);
		      return true;
		    }
next_after_fail2489:;
		  }
	          break;
	        }
	      case ABS_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  {
		    tree captures[2] ATTRIBUTE_UNUSED = { _p0, _q30 };
		    const combined_fn hypots = CFN_BUILT_IN_HYPOT;
		    gimple_seq *lseq = seq;
		    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2490;
		    {
		      res_op->set_op (hypots, type, 2);
		      res_op->ops[0] = captures[0];
		      res_op->ops[1] = captures[1];
		      res_op->resimplify (lseq, valueize);
		      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1164, __FILE__, __LINE__, true);
		      return true;
		    }
next_after_fail2490:;
		  }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  switch (TREE_CODE (_p0))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p0))
        {
	  if (gcall *_c1 = dyn_cast <gcall *> (_d1))
	    switch (gimple_call_combined_fn (_c1))
	      {
	      case CFN_BUILT_IN_COPYSIGN:
	        if (gimple_call_num_args (_c1) == 2)
	          {
		    tree _q20 = gimple_call_arg (_c1, 0);
		    _q20 = do_valueize (valueize, _q20);
		    tree _q21 = gimple_call_arg (_c1, 1);
		    _q21 = do_valueize (valueize, _q21);
		    {
		      tree captures[3] ATTRIBUTE_UNUSED = { _q20, _q21, _p1 };
		      if (gimple_simplify_433 (res_op, seq, valueize, type, captures, CFN_BUILT_IN_COPYSIGN, CFN_BUILT_IN_HYPOT))
		        return true;
		    }
	          }
	        break;
	      case CFN_BUILT_IN_COPYSIGNF:
	        if (gimple_call_num_args (_c1) == 2)
	          {
		    tree _q20 = gimple_call_arg (_c1, 0);
		    _q20 = do_valueize (valueize, _q20);
		    tree _q21 = gimple_call_arg (_c1, 1);
		    _q21 = do_valueize (valueize, _q21);
		    {
		      tree captures[3] ATTRIBUTE_UNUSED = { _q20, _q21, _p1 };
		      if (gimple_simplify_433 (res_op, seq, valueize, type, captures, CFN_BUILT_IN_COPYSIGNF, CFN_BUILT_IN_HYPOT))
		        return true;
		    }
	          }
	        break;
	      case CFN_BUILT_IN_COPYSIGNL:
	        if (gimple_call_num_args (_c1) == 2)
	          {
		    tree _q20 = gimple_call_arg (_c1, 0);
		    _q20 = do_valueize (valueize, _q20);
		    tree _q21 = gimple_call_arg (_c1, 1);
		    _q21 = do_valueize (valueize, _q21);
		    {
		      tree captures[3] ATTRIBUTE_UNUSED = { _q20, _q21, _p1 };
		      if (gimple_simplify_433 (res_op, seq, valueize, type, captures, CFN_BUILT_IN_COPYSIGNL, CFN_BUILT_IN_HYPOT))
		        return true;
		    }
	          }
	        break;
	      case CFN_COPYSIGN:
	        if (gimple_call_num_args (_c1) == 2)
	          {
		    tree _q20 = gimple_call_arg (_c1, 0);
		    _q20 = do_valueize (valueize, _q20);
		    tree _q21 = gimple_call_arg (_c1, 1);
		    _q21 = do_valueize (valueize, _q21);
		    {
		      tree captures[3] ATTRIBUTE_UNUSED = { _q20, _q21, _p1 };
		      if (gimple_simplify_433 (res_op, seq, valueize, type, captures, CFN_COPYSIGN, CFN_BUILT_IN_HYPOT))
		        return true;
		    }
	          }
	        break;
	      default:;
	      }
        }
      break;
    default:;
    }
  switch (TREE_CODE (_p1))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p1))
        {
	  if (gcall *_c1 = dyn_cast <gcall *> (_d1))
	    switch (gimple_call_combined_fn (_c1))
	      {
	      case CFN_BUILT_IN_COPYSIGN:
	        if (gimple_call_num_args (_c1) == 2)
	          {
		    tree _q30 = gimple_call_arg (_c1, 0);
		    _q30 = do_valueize (valueize, _q30);
		    tree _q31 = gimple_call_arg (_c1, 1);
		    _q31 = do_valueize (valueize, _q31);
		    {
		      tree captures[3] ATTRIBUTE_UNUSED = { _p0, _q30, _q31 };
		      if (gimple_simplify_434 (res_op, seq, valueize, type, captures, CFN_BUILT_IN_COPYSIGN, CFN_BUILT_IN_HYPOT))
		        return true;
		    }
	          }
	        break;
	      case CFN_BUILT_IN_COPYSIGNF:
	        if (gimple_call_num_args (_c1) == 2)
	          {
		    tree _q30 = gimple_call_arg (_c1, 0);
		    _q30 = do_valueize (valueize, _q30);
		    tree _q31 = gimple_call_arg (_c1, 1);
		    _q31 = do_valueize (valueize, _q31);
		    {
		      tree captures[3] ATTRIBUTE_UNUSED = { _p0, _q30, _q31 };
		      if (gimple_simplify_434 (res_op, seq, valueize, type, captures, CFN_BUILT_IN_COPYSIGNF, CFN_BUILT_IN_HYPOT))
		        return true;
		    }
	          }
	        break;
	      case CFN_BUILT_IN_COPYSIGNL:
	        if (gimple_call_num_args (_c1) == 2)
	          {
		    tree _q30 = gimple_call_arg (_c1, 0);
		    _q30 = do_valueize (valueize, _q30);
		    tree _q31 = gimple_call_arg (_c1, 1);
		    _q31 = do_valueize (valueize, _q31);
		    {
		      tree captures[3] ATTRIBUTE_UNUSED = { _p0, _q30, _q31 };
		      if (gimple_simplify_434 (res_op, seq, valueize, type, captures, CFN_BUILT_IN_COPYSIGNL, CFN_BUILT_IN_HYPOT))
		        return true;
		    }
	          }
	        break;
	      case CFN_COPYSIGN:
	        if (gimple_call_num_args (_c1) == 2)
	          {
		    tree _q30 = gimple_call_arg (_c1, 0);
		    _q30 = do_valueize (valueize, _q30);
		    tree _q31 = gimple_call_arg (_c1, 1);
		    _q31 = do_valueize (valueize, _q31);
		    {
		      tree captures[3] ATTRIBUTE_UNUSED = { _p0, _q30, _q31 };
		      if (gimple_simplify_434 (res_op, seq, valueize, type, captures, CFN_COPYSIGN, CFN_BUILT_IN_HYPOT))
		        return true;
		    }
	          }
	        break;
	      default:;
	      }
        }
      break;
    default:;
    }
if (real_zerop (_p1))
  {
    {
      tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
      if (gimple_simplify_435 (res_op, seq, valueize, type, captures, CFN_BUILT_IN_HYPOT))
        return true;
    }
  }
  if (real_zerop (_p0))
    {
      {
	tree captures[2] ATTRIBUTE_UNUSED = { _p1, _p0 };
	if (gimple_simplify_435 (res_op, seq, valueize, type, captures, CFN_BUILT_IN_HYPOT))
	  return true;
      }
    }
  if ((_p1 == _p0 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _p0, 0) && types_match (_p1, _p0)))
    {
      {
	tree captures[1] ATTRIBUTE_UNUSED = { _p0 };
	if (gimple_simplify_436 (res_op, seq, valueize, type, captures, CFN_BUILT_IN_HYPOT))
	  return true;
      }
    }
  return false;
}

bool
gimple_simplify_MIN_EXPR (gimple_match_op *res_op, gimple_seq *seq,
                 tree (*valueize)(tree) ATTRIBUTE_UNUSED,
                 code_helper ARG_UNUSED (code), tree ARG_UNUSED (type), tree _p0, tree _p1)
{
  const bool debug_dump = dump_file && (dump_flags & TDF_FOLDING);
  if ((_p1 == _p0 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _p0, 0) && types_match (_p1, _p0)))
    {
      {
	tree captures[1] ATTRIBUTE_UNUSED = { _p0 };
	if (gimple_simplify_590 (res_op, seq, valueize, type, captures, MIN_EXPR))
	  return true;
      }
    }
  switch (TREE_CODE (_p0))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p0))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case MIN_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  if (tree_swap_operands_p (_q20, _q21))
		    std::swap (_q20, _q21);
		  if ((_p1 == _q20 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q20, 0) && types_match (_p1, _q20)))
		    {
		      {
			tree captures[3] ATTRIBUTE_UNUSED = { _p0, _q20, _q21 };
			if (gimple_simplify_591 (res_op, seq, valueize, type, captures, MIN_EXPR))
			  return true;
		      }
		    }
		  if ((_p1 == _q21 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q21, 0) && types_match (_p1, _q21)))
		    {
		      {
			tree captures[3] ATTRIBUTE_UNUSED = { _p0, _q21, _q20 };
			if (gimple_simplify_591 (res_op, seq, valueize, type, captures, MIN_EXPR))
			  return true;
		      }
		    }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  switch (TREE_CODE (_p1))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p1))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case MIN_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  if (tree_swap_operands_p (_q30, _q31))
		    std::swap (_q30, _q31);
		  if ((_q30 == _p0 && ! TREE_SIDE_EFFECTS (_q30)) || (operand_equal_p (_q30, _p0, 0) && types_match (_q30, _p0)))
		    {
		      {
			tree captures[3] ATTRIBUTE_UNUSED = { _p1, _p0, _q31 };
			if (gimple_simplify_592 (res_op, seq, valueize, type, captures, MIN_EXPR))
			  return true;
		      }
		    }
		  if ((_q31 == _p0 && ! TREE_SIDE_EFFECTS (_q31)) || (operand_equal_p (_q31, _p0, 0) && types_match (_q31, _p0)))
		    {
		      {
			tree captures[3] ATTRIBUTE_UNUSED = { _p1, _p0, _q30 };
			if (gimple_simplify_592 (res_op, seq, valueize, type, captures, MIN_EXPR))
			  return true;
		      }
		    }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  switch (TREE_CODE (_p0))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p0))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case MAX_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  if (tree_swap_operands_p (_q20, _q21))
		    std::swap (_q20, _q21);
		  if ((_p1 == _q21 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q21, 0) && types_match (_p1, _q21)))
		    {
		      {
			tree captures[2] ATTRIBUTE_UNUSED = { _q20, _q21 };
			if (gimple_simplify_593 (res_op, seq, valueize, type, captures))
			  return true;
		      }
		    }
		  if ((_p1 == _q20 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q20, 0) && types_match (_p1, _q20)))
		    {
		      {
			tree captures[2] ATTRIBUTE_UNUSED = { _q21, _q20 };
			if (gimple_simplify_593 (res_op, seq, valueize, type, captures))
			  return true;
		      }
		    }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  switch (TREE_CODE (_p1))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p1))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case MAX_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  if (tree_swap_operands_p (_q30, _q31))
		    std::swap (_q30, _q31);
		  if ((_q31 == _p0 && ! TREE_SIDE_EFFECTS (_q31)) || (operand_equal_p (_q31, _p0, 0) && types_match (_q31, _p0)))
		    {
		      {
			tree captures[2] ATTRIBUTE_UNUSED = { _q30, _p0 };
			if (gimple_simplify_593 (res_op, seq, valueize, type, captures))
			  return true;
		      }
		    }
		  if ((_q30 == _p0 && ! TREE_SIDE_EFFECTS (_q30)) || (operand_equal_p (_q30, _p0, 0) && types_match (_q30, _p0)))
		    {
		      {
			tree captures[2] ATTRIBUTE_UNUSED = { _q31, _p0 };
			if (gimple_simplify_593 (res_op, seq, valueize, type, captures))
			  return true;
		      }
		    }
	          break;
	        }
	      case NEGATE_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  if ((_q30 == _p0 && ! TREE_SIDE_EFFECTS (_q30)) || (operand_equal_p (_q30, _p0, 0) && types_match (_q30, _p0)))
		    {
		      {
			tree captures[1] ATTRIBUTE_UNUSED = { _p0 };
			if (gimple_simplify_594 (res_op, seq, valueize, type, captures))
			  return true;
		      }
		    }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  switch (TREE_CODE (_p0))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p0))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case NEGATE_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  if ((_p1 == _q20 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q20, 0) && types_match (_p1, _q20)))
		    {
		      {
			tree captures[1] ATTRIBUTE_UNUSED = { _q20 };
			if (gimple_simplify_594 (res_op, seq, valueize, type, captures))
			  return true;
		      }
		    }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  {
    tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
    if (INTEGRAL_TYPE_P (type)
 && TYPE_MIN_VALUE (type)
 && operand_equal_p (captures[1], TYPE_MIN_VALUE (type), OEP_ONLY_CONST)
)
      {
	gimple_seq *lseq = seq;
	if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2518;
	{
	  tree tem;
	  tem = captures[1];
	  res_op->set_value (tem);
	  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1175, __FILE__, __LINE__, true);
	  return true;
	}
next_after_fail2518:;
      }
    else
      {
	if (INTEGRAL_TYPE_P (type)
 && TYPE_MAX_VALUE (type)
 && operand_equal_p (captures[1], TYPE_MAX_VALUE (type), OEP_ONLY_CONST)
)
	  {
	    gimple_seq *lseq = seq;
	    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2519;
	    {
	      tree tem;
	      tem = captures[0];
	      res_op->set_value (tem);
	      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1176, __FILE__, __LINE__, true);
	      return true;
	    }
next_after_fail2519:;
	  }
      }
  }
  switch (TREE_CODE (_p1))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p1))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case PLUS_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  if (tree_swap_operands_p (_q30, _q31))
		    std::swap (_q30, _q31);
		  if ((_q30 == _p0 && ! TREE_SIDE_EFFECTS (_q30)) || (operand_equal_p (_q30, _p0, 0) && types_match (_q30, _p0)))
		    {
		      switch (TREE_CODE (_q31))
		        {
			case INTEGER_CST:
			  {
			    {
			      tree captures[3] ATTRIBUTE_UNUSED = { _p0, _p1, _q31 };
			      if (TYPE_OVERFLOW_UNDEFINED (TREE_TYPE (captures[0]))
)
				{
				  if (tree_int_cst_sgn (captures[2]) > 0
)
				    {
				      gimple_seq *lseq = seq;
				      if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2520;
				      {
					tree tem;
					tem = captures[0];
					res_op->set_value (tem);
					if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1177, __FILE__, __LINE__, true);
					return true;
				      }
next_after_fail2520:;
				    }
				  else
				    {
				      gimple_seq *lseq = seq;
				      if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2521;
				      {
					tree tem;
					tem = captures[1];
					res_op->set_value (tem);
					if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1178, __FILE__, __LINE__, true);
					return true;
				      }
next_after_fail2521:;
				    }
				}
			    }
			    break;
			  }
		        default:;
		        }
		    }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  switch (TREE_CODE (_p0))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p0))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case PLUS_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  if (tree_swap_operands_p (_q20, _q21))
		    std::swap (_q20, _q21);
		  switch (TREE_CODE (_q21))
		    {
		    case INTEGER_CST:
		      {
			if ((_p1 == _q20 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _q20, 0) && types_match (_p1, _q20)))
			  {
			    {
			      tree captures[3] ATTRIBUTE_UNUSED = { _q20, _p0, _q21 };
			      if (TYPE_OVERFLOW_UNDEFINED (TREE_TYPE (captures[0]))
)
				{
				  if (tree_int_cst_sgn (captures[2]) > 0
)
				    {
				      gimple_seq *lseq = seq;
				      if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2522;
				      {
					tree tem;
					tem = captures[0];
					res_op->set_value (tem);
					if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1177, __FILE__, __LINE__, true);
					return true;
				      }
next_after_fail2522:;
				    }
				  else
				    {
				      gimple_seq *lseq = seq;
				      if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2523;
				      {
					tree tem;
					tem = captures[1];
					res_op->set_value (tem);
					if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1178, __FILE__, __LINE__, true);
					return true;
				      }
next_after_fail2523:;
				    }
				}
			    }
			  }
		        break;
		      }
		    default:;
		    }
	          break;
	        }
	      case MIN_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  if (tree_swap_operands_p (_q20, _q21))
		    std::swap (_q20, _q21);
		  switch (TREE_CODE (_p1))
		    {
		    case SSA_NAME:
		      if (gimple *_d2 = get_def (valueize, _p1))
		        {
			  if (gassign *_a2 = dyn_cast <gassign *> (_d2))
			    switch (gimple_assign_rhs_code (_a2))
			      {
			      case MAX_EXPR:
			        {
				  tree _q50 = gimple_assign_rhs1 (_a2);
				  _q50 = do_valueize (valueize, _q50);
				  tree _q51 = gimple_assign_rhs2 (_a2);
				  _q51 = do_valueize (valueize, _q51);
				  if (tree_swap_operands_p (_q50, _q51))
				    std::swap (_q50, _q51);
				  if ((_q50 == _q20 && ! TREE_SIDE_EFFECTS (_q50)) || (operand_equal_p (_q50, _q20, 0) && types_match (_q50, _q20)))
				    {
				      if ((_q51 == _q21 && ! TREE_SIDE_EFFECTS (_q51)) || (operand_equal_p (_q51, _q21, 0) && types_match (_q51, _q21)))
					{
					  {
					    tree captures[2] ATTRIBUTE_UNUSED = { _q20, _q21 };
					    if (!HONOR_NANS (captures[0])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2524;
						{
						  res_op->set_op (MIN_EXPR, type, 2);
						  res_op->ops[0] = captures[0];
						  res_op->ops[1] = captures[1];
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1021, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2524:;
					      }
					  }
				        }
				    }
				  if ((_q50 == _q21 && ! TREE_SIDE_EFFECTS (_q50)) || (operand_equal_p (_q50, _q21, 0) && types_match (_q50, _q21)))
				    {
				      if ((_q51 == _q20 && ! TREE_SIDE_EFFECTS (_q51)) || (operand_equal_p (_q51, _q20, 0) && types_match (_q51, _q20)))
					{
					  {
					    tree captures[2] ATTRIBUTE_UNUSED = { _q21, _q20 };
					    if (!HONOR_NANS (captures[0])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2525;
						{
						  res_op->set_op (MIN_EXPR, type, 2);
						  res_op->ops[0] = captures[0];
						  res_op->ops[1] = captures[1];
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1021, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2525:;
					      }
					  }
				        }
				    }
			          break;
			        }
			      default:;
			      }
		        }
		      break;
		    default:;
		    }
	          break;
	        }
	      case MAX_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  if (tree_swap_operands_p (_q20, _q21))
		    std::swap (_q20, _q21);
		  switch (TREE_CODE (_p1))
		    {
		    case SSA_NAME:
		      if (gimple *_d2 = get_def (valueize, _p1))
		        {
			  if (gassign *_a2 = dyn_cast <gassign *> (_d2))
			    switch (gimple_assign_rhs_code (_a2))
			      {
			      case MIN_EXPR:
			        {
				  tree _q50 = gimple_assign_rhs1 (_a2);
				  _q50 = do_valueize (valueize, _q50);
				  tree _q51 = gimple_assign_rhs2 (_a2);
				  _q51 = do_valueize (valueize, _q51);
				  if (tree_swap_operands_p (_q50, _q51))
				    std::swap (_q50, _q51);
				  if ((_q50 == _q20 && ! TREE_SIDE_EFFECTS (_q50)) || (operand_equal_p (_q50, _q20, 0) && types_match (_q50, _q20)))
				    {
				      if ((_q51 == _q21 && ! TREE_SIDE_EFFECTS (_q51)) || (operand_equal_p (_q51, _q21, 0) && types_match (_q51, _q21)))
					{
					  {
					    tree captures[2] ATTRIBUTE_UNUSED = { _q20, _q21 };
					    if (!HONOR_NANS (captures[0])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2526;
						{
						  res_op->set_op (MIN_EXPR, type, 2);
						  res_op->ops[0] = captures[0];
						  res_op->ops[1] = captures[1];
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1021, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2526:;
					      }
					  }
				        }
				    }
				  if ((_q50 == _q21 && ! TREE_SIDE_EFFECTS (_q50)) || (operand_equal_p (_q50, _q21, 0) && types_match (_q50, _q21)))
				    {
				      if ((_q51 == _q20 && ! TREE_SIDE_EFFECTS (_q51)) || (operand_equal_p (_q51, _q20, 0) && types_match (_q51, _q20)))
					{
					  {
					    tree captures[2] ATTRIBUTE_UNUSED = { _q20, _q21 };
					    if (!HONOR_NANS (captures[0])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2527;
						{
						  res_op->set_op (MIN_EXPR, type, 2);
						  res_op->ops[0] = captures[0];
						  res_op->ops[1] = captures[1];
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1021, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2527:;
					      }
					  }
				        }
				    }
			          break;
			        }
			      default:;
			      }
		        }
		      break;
		    default:;
		    }
	          break;
	        }
	      CASE_CONVERT:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  switch (TREE_CODE (_q20))
		    {
		    case SSA_NAME:
		      if (gimple *_d2 = get_def (valueize, _q20))
		        {
			  if (gassign *_a2 = dyn_cast <gassign *> (_d2))
			    switch (gimple_assign_rhs_code (_a2))
			      {
			      case ADDR_EXPR:
			        {
				  switch (TREE_CODE (_p1))
				    {
				    case SSA_NAME:
				      if (gimple *_d3 = get_def (valueize, _p1))
				        {
					  if (gassign *_a3 = dyn_cast <gassign *> (_d3))
					    switch (gimple_assign_rhs_code (_a3))
					      {
					      CASE_CONVERT:
					        {
						  tree _q40 = gimple_assign_rhs1 (_a3);
						  _q40 = do_valueize (valueize, _q40);
						  switch (TREE_CODE (_q40))
						    {
						    case SSA_NAME:
						      if (gimple *_d4 = get_def (valueize, _q40))
						        {
							  if (gassign *_a4 = dyn_cast <gassign *> (_d4))
							    switch (gimple_assign_rhs_code (_a4))
							      {
							      case ADDR_EXPR:
							        {
								  {
								    tree captures[4] ATTRIBUTE_UNUSED = { _p0, _q20, _p1, _q40 };
								    if (gimple_simplify_595 (res_op, seq, valueize, type, captures, MIN_EXPR, LT_EXPR))
								      return true;
								  }
							          break;
							        }
							      default:;
							      }
						        }
						      break;
						    case ADDR_EXPR:
						      {
							{
							  tree captures[4] ATTRIBUTE_UNUSED = { _p0, _q20, _p1, _q40 };
							  if (gimple_simplify_595 (res_op, seq, valueize, type, captures, MIN_EXPR, LT_EXPR))
							    return true;
							}
						        break;
						      }
						    default:;
						    }
					          break;
					        }
					      case ADDR_EXPR:
					        {
						  {
						    tree captures[4] ATTRIBUTE_UNUSED = { _p0, _q20, _p1, _p1 };
						    if (gimple_simplify_596 (res_op, seq, valueize, type, captures, MIN_EXPR, LT_EXPR))
						      return true;
						  }
					          break;
					        }
					      default:;
					      }
				        }
				      break;
				    case ADDR_EXPR:
				      {
					{
					  tree captures[4] ATTRIBUTE_UNUSED = { _p0, _q20, _p1, _p1 };
					  if (gimple_simplify_596 (res_op, seq, valueize, type, captures, MIN_EXPR, LT_EXPR))
					    return true;
					}
				        break;
				      }
				    default:;
				    }
			          break;
			        }
			      default:;
			      }
		        }
		      break;
		    case ADDR_EXPR:
		      {
			switch (TREE_CODE (_p1))
			  {
			  case SSA_NAME:
			    if (gimple *_d2 = get_def (valueize, _p1))
			      {
				if (gassign *_a2 = dyn_cast <gassign *> (_d2))
				  switch (gimple_assign_rhs_code (_a2))
				    {
				    CASE_CONVERT:
				      {
					tree _q40 = gimple_assign_rhs1 (_a2);
					_q40 = do_valueize (valueize, _q40);
					switch (TREE_CODE (_q40))
					  {
					  case SSA_NAME:
					    if (gimple *_d3 = get_def (valueize, _q40))
					      {
						if (gassign *_a3 = dyn_cast <gassign *> (_d3))
						  switch (gimple_assign_rhs_code (_a3))
						    {
						    case ADDR_EXPR:
						      {
							{
							  tree captures[4] ATTRIBUTE_UNUSED = { _p0, _q20, _p1, _q40 };
							  if (gimple_simplify_595 (res_op, seq, valueize, type, captures, MIN_EXPR, LT_EXPR))
							    return true;
							}
						        break;
						      }
						    default:;
						    }
					      }
					    break;
					  case ADDR_EXPR:
					    {
					      {
						tree captures[4] ATTRIBUTE_UNUSED = { _p0, _q20, _p1, _q40 };
						if (gimple_simplify_595 (res_op, seq, valueize, type, captures, MIN_EXPR, LT_EXPR))
						  return true;
					      }
					      break;
					    }
				          default:;
				          }
				        break;
				      }
				    case ADDR_EXPR:
				      {
					{
					  tree captures[4] ATTRIBUTE_UNUSED = { _p0, _q20, _p1, _p1 };
					  if (gimple_simplify_596 (res_op, seq, valueize, type, captures, MIN_EXPR, LT_EXPR))
					    return true;
					}
				        break;
				      }
				    default:;
				    }
			      }
			    break;
			  case ADDR_EXPR:
			    {
			      {
				tree captures[4] ATTRIBUTE_UNUSED = { _p0, _q20, _p1, _p1 };
				if (gimple_simplify_596 (res_op, seq, valueize, type, captures, MIN_EXPR, LT_EXPR))
				  return true;
			      }
			      break;
			    }
		          default:;
		          }
		        break;
		      }
		    default:;
		    }
	          break;
	        }
	      case ADDR_EXPR:
	        {
		  switch (TREE_CODE (_p1))
		    {
		    case SSA_NAME:
		      if (gimple *_d2 = get_def (valueize, _p1))
		        {
			  if (gassign *_a2 = dyn_cast <gassign *> (_d2))
			    switch (gimple_assign_rhs_code (_a2))
			      {
			      CASE_CONVERT:
			        {
				  tree _q30 = gimple_assign_rhs1 (_a2);
				  _q30 = do_valueize (valueize, _q30);
				  switch (TREE_CODE (_q30))
				    {
				    case SSA_NAME:
				      if (gimple *_d3 = get_def (valueize, _q30))
				        {
					  if (gassign *_a3 = dyn_cast <gassign *> (_d3))
					    switch (gimple_assign_rhs_code (_a3))
					      {
					      case ADDR_EXPR:
					        {
						  {
						    tree captures[4] ATTRIBUTE_UNUSED = { _p0, _p0, _p1, _q30 };
						    if (gimple_simplify_597 (res_op, seq, valueize, type, captures, MIN_EXPR, LT_EXPR))
						      return true;
						  }
					          break;
					        }
					      default:;
					      }
				        }
				      break;
				    case ADDR_EXPR:
				      {
					{
					  tree captures[4] ATTRIBUTE_UNUSED = { _p0, _p0, _p1, _q30 };
					  if (gimple_simplify_597 (res_op, seq, valueize, type, captures, MIN_EXPR, LT_EXPR))
					    return true;
					}
				        break;
				      }
				    default:;
				    }
			          break;
			        }
			      case ADDR_EXPR:
			        {
				  {
				    tree captures[4] ATTRIBUTE_UNUSED = { _p0, _p0, _p1, _p1 };
				    if (gimple_simplify_598 (res_op, seq, valueize, type, captures, MIN_EXPR, LT_EXPR))
				      return true;
				  }
			          break;
			        }
			      default:;
			      }
		        }
		      break;
		    case ADDR_EXPR:
		      {
			{
			  tree captures[4] ATTRIBUTE_UNUSED = { _p0, _p0, _p1, _p1 };
			  if (gimple_simplify_598 (res_op, seq, valueize, type, captures, MIN_EXPR, LT_EXPR))
			    return true;
			}
		        break;
		      }
		    default:;
		    }
	          break;
	        }
	      case NEGATE_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  switch (TREE_CODE (_p1))
		    {
		    case SSA_NAME:
		      if (gimple *_d2 = get_def (valueize, _p1))
		        {
			  if (gassign *_a2 = dyn_cast <gassign *> (_d2))
			    switch (gimple_assign_rhs_code (_a2))
			      {
			      case NEGATE_EXPR:
			        {
				  tree _q40 = gimple_assign_rhs1 (_a2);
				  _q40 = do_valueize (valueize, _q40);
				  {
				    tree captures[4] ATTRIBUTE_UNUSED = { _p0, _q20, _p1, _q40 };
				    if (FLOAT_TYPE_P (TREE_TYPE (captures[1]))
 || (ANY_INTEGRAL_TYPE_P (TREE_TYPE (captures[1]))
 && TYPE_OVERFLOW_UNDEFINED (TREE_TYPE (captures[1])))
)
				      {
					gimple_seq *lseq = seq;
					if (lseq
					    && (!single_use (captures[0])
					        || !single_use (captures[2])))
					  lseq = NULL;
					if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2528;
					{
					  res_op->set_op (NEGATE_EXPR, type, 1);
					  {
					    tree _o1[2], _r1;
					    _o1[0] = captures[1];
					    _o1[1] = captures[3];
					    gimple_match_op tem_op (res_op->cond.any_else (), MAX_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
					    tem_op.resimplify (lseq, valueize);
					    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
					    if (!_r1) goto next_after_fail2528;
					    res_op->ops[0] = _r1;
					  }
					  res_op->resimplify (lseq, valueize);
					  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1179, __FILE__, __LINE__, true);
					  return true;
					}
next_after_fail2528:;
				      }
				  }
			          break;
			        }
			      default:;
			      }
		        }
		      break;
		    default:;
		    }
	          break;
	        }
	      case BIT_NOT_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  switch (TREE_CODE (_p1))
		    {
		    case SSA_NAME:
		      if (gimple *_d2 = get_def (valueize, _p1))
		        {
			  if (gassign *_a2 = dyn_cast <gassign *> (_d2))
			    switch (gimple_assign_rhs_code (_a2))
			      {
			      case BIT_NOT_EXPR:
			        {
				  tree _q40 = gimple_assign_rhs1 (_a2);
				  _q40 = do_valueize (valueize, _q40);
				  {
				    tree captures[4] ATTRIBUTE_UNUSED = { _p0, _q20, _p1, _q40 };
				    if (gimple_simplify_599 (res_op, seq, valueize, type, captures, MIN_EXPR, MAX_EXPR))
				      return true;
				  }
			          break;
			        }
			      default:;
			      }
		        }
		      break;
		    default:;
		    }
	          break;
	        }
	      case VEC_COND_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  tree _q22 = gimple_assign_rhs3 (_a1);
		  _q22 = do_valueize (valueize, _q22);
		  switch (TREE_CODE (_p1))
		    {
		    case SSA_NAME:
		      if (gimple *_d2 = get_def (valueize, _p1))
		        {
			  if (gassign *_a2 = dyn_cast <gassign *> (_d2))
			    switch (gimple_assign_rhs_code (_a2))
			      {
			      case VEC_COND_EXPR:
			        {
				  tree _q60 = gimple_assign_rhs1 (_a2);
				  _q60 = do_valueize (valueize, _q60);
				  tree _q61 = gimple_assign_rhs2 (_a2);
				  _q61 = do_valueize (valueize, _q61);
				  tree _q62 = gimple_assign_rhs3 (_a2);
				  _q62 = do_valueize (valueize, _q62);
				  if ((_q60 == _q20 && ! TREE_SIDE_EFFECTS (_q60)) || (operand_equal_p (_q60, _q20, 0) && types_match (_q60, _q20)))
				    {
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _q20, _q21, _q22, _p1, _q61, _q62 };
					if (VECTOR_TYPE_P (type)
 && (TREE_CODE_CLASS (MIN_EXPR) != tcc_comparison
 || types_match (type, TREE_TYPE (captures[2]))
 || expand_vec_cond_expr_p (type, TREE_TYPE (captures[1]))
 || (optimize_vectors_before_lowering_p ()
 && !expand_vec_cond_expr_p (TREE_TYPE (captures[2]), TREE_TYPE (captures[1]))))
)
					  {
					    gimple_seq *lseq = seq;
					    if (lseq
					        && (!single_use (captures[0])
					            || !single_use (captures[4])))
					      lseq = NULL;
					    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2529;
					    {
					      res_op->set_op (VEC_COND_EXPR, type, 3);
					      res_op->ops[0] = captures[1];
					      {
						tree _o1[2], _r1;
						_o1[0] = captures[2];
						_o1[1] = captures[5];
						gimple_match_op tem_op (res_op->cond.any_else (), MIN_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
						tem_op.resimplify (NULL, valueize);
						_r1 = maybe_push_res_to_seq (&tem_op, NULL);
						if (!_r1) goto next_after_fail2529;
						res_op->ops[1] = _r1;
					      }
					      {
						tree _o1[2], _r1;
						_o1[0] = captures[3];
						_o1[1] = captures[6];
						gimple_match_op tem_op (res_op->cond.any_else (), MIN_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
						tem_op.resimplify (NULL, valueize);
						_r1 = maybe_push_res_to_seq (&tem_op, NULL);
						if (!_r1) goto next_after_fail2529;
						res_op->ops[2] = _r1;
					      }
					      res_op->resimplify (lseq, valueize);
					      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1022, __FILE__, __LINE__, true);
					      return true;
					    }
next_after_fail2529:;
					  }
				      }
				    }
			          break;
			        }
			      default:;
			      }
		        }
		      break;
		    default:;
		    }
		  {
		    tree captures[5] ATTRIBUTE_UNUSED = { _p0, _q20, _q21, _q22, _p1 };
		    if (VECTOR_TYPE_P (type)
 && (TREE_CODE_CLASS (MIN_EXPR) != tcc_comparison
 || types_match (type, TREE_TYPE (captures[2]))
 || expand_vec_cond_expr_p (type, TREE_TYPE (captures[1]))
 || (optimize_vectors_before_lowering_p ()
 && !expand_vec_cond_expr_p (TREE_TYPE (captures[2]), TREE_TYPE (captures[1]))))
)
		      {
			gimple_seq *lseq = seq;
			if (lseq
			    && (!single_use (captures[0])))
			  lseq = NULL;
			if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2530;
			{
			  res_op->set_op (VEC_COND_EXPR, type, 3);
			  res_op->ops[0] = captures[1];
			  {
			    tree _o1[2], _r1;
			    _o1[0] = captures[2];
			    _o1[1] = captures[4];
			    gimple_match_op tem_op (res_op->cond.any_else (), MIN_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
			    tem_op.resimplify (NULL, valueize);
			    _r1 = maybe_push_res_to_seq (&tem_op, NULL);
			    if (!_r1) goto next_after_fail2530;
			    res_op->ops[1] = _r1;
			  }
			  {
			    tree _o1[2], _r1;
			    _o1[0] = captures[3];
			    _o1[1] = captures[4];
			    gimple_match_op tem_op (res_op->cond.any_else (), MIN_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
			    tem_op.resimplify (NULL, valueize);
			    _r1 = maybe_push_res_to_seq (&tem_op, NULL);
			    if (!_r1) goto next_after_fail2530;
			    res_op->ops[2] = _r1;
			  }
			  res_op->resimplify (lseq, valueize);
			  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1023, __FILE__, __LINE__, true);
			  return true;
			}
next_after_fail2530:;
		      }
		  }
	          break;
	        }
	      default:;
	      }
        }
      break;
    case ADDR_EXPR:
      {
	switch (TREE_CODE (_p1))
	  {
	  case SSA_NAME:
	    if (gimple *_d1 = get_def (valueize, _p1))
	      {
		if (gassign *_a1 = dyn_cast <gassign *> (_d1))
		  switch (gimple_assign_rhs_code (_a1))
		    {
		    CASE_CONVERT:
		      {
			tree _q30 = gimple_assign_rhs1 (_a1);
			_q30 = do_valueize (valueize, _q30);
			switch (TREE_CODE (_q30))
			  {
			  case SSA_NAME:
			    if (gimple *_d2 = get_def (valueize, _q30))
			      {
				if (gassign *_a2 = dyn_cast <gassign *> (_d2))
				  switch (gimple_assign_rhs_code (_a2))
				    {
				    case ADDR_EXPR:
				      {
					{
					  tree captures[4] ATTRIBUTE_UNUSED = { _p0, _p0, _p1, _q30 };
					  if (gimple_simplify_597 (res_op, seq, valueize, type, captures, MIN_EXPR, LT_EXPR))
					    return true;
					}
				        break;
				      }
				    default:;
				    }
			      }
			    break;
			  case ADDR_EXPR:
			    {
			      {
				tree captures[4] ATTRIBUTE_UNUSED = { _p0, _p0, _p1, _q30 };
				if (gimple_simplify_597 (res_op, seq, valueize, type, captures, MIN_EXPR, LT_EXPR))
				  return true;
			      }
			      break;
			    }
		          default:;
		          }
		        break;
		      }
		    case ADDR_EXPR:
		      {
			{
			  tree captures[4] ATTRIBUTE_UNUSED = { _p0, _p0, _p1, _p1 };
			  if (gimple_simplify_598 (res_op, seq, valueize, type, captures, MIN_EXPR, LT_EXPR))
			    return true;
			}
		        break;
		      }
		    default:;
		    }
	      }
	    break;
	  case ADDR_EXPR:
	    {
	      {
		tree captures[4] ATTRIBUTE_UNUSED = { _p0, _p0, _p1, _p1 };
		if (gimple_simplify_598 (res_op, seq, valueize, type, captures, MIN_EXPR, LT_EXPR))
		  return true;
	      }
	      break;
	    }
          default:;
          }
        break;
      }
    default:;
    }
  switch (TREE_CODE (_p1))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p1))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case VEC_COND_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  tree _q32 = gimple_assign_rhs3 (_a1);
		  _q32 = do_valueize (valueize, _q32);
		  {
		    tree captures[5] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _q32 };
		    if (VECTOR_TYPE_P (type)
 && (TREE_CODE_CLASS (MIN_EXPR) != tcc_comparison
 || types_match (type, TREE_TYPE (captures[3]))
 || expand_vec_cond_expr_p (type, TREE_TYPE (captures[2]))
 || (optimize_vectors_before_lowering_p ()
 && !expand_vec_cond_expr_p (TREE_TYPE (captures[3]), TREE_TYPE (captures[2]))))
)
		      {
			gimple_seq *lseq = seq;
			if (lseq
			    && (!single_use (captures[1])))
			  lseq = NULL;
			if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2531;
			{
			  res_op->set_op (VEC_COND_EXPR, type, 3);
			  res_op->ops[0] = captures[2];
			  {
			    tree _o1[2], _r1;
			    _o1[0] = captures[0];
			    _o1[1] = captures[3];
			    gimple_match_op tem_op (res_op->cond.any_else (), MIN_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
			    tem_op.resimplify (NULL, valueize);
			    _r1 = maybe_push_res_to_seq (&tem_op, NULL);
			    if (!_r1) goto next_after_fail2531;
			    res_op->ops[1] = _r1;
			  }
			  {
			    tree _o1[2], _r1;
			    _o1[0] = captures[0];
			    _o1[1] = captures[4];
			    gimple_match_op tem_op (res_op->cond.any_else (), MIN_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
			    tem_op.resimplify (NULL, valueize);
			    _r1 = maybe_push_res_to_seq (&tem_op, NULL);
			    if (!_r1) goto next_after_fail2531;
			    res_op->ops[2] = _r1;
			  }
			  res_op->resimplify (lseq, valueize);
			  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1024, __FILE__, __LINE__, true);
			  return true;
			}
next_after_fail2531:;
		      }
		  }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  if (gimple_zero_one_valued_p (_p0, valueize))
    {
      if (gimple_zero_one_valued_p (_p1, valueize))
	{
	  {
	    tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
	    if (gimple_simplify_600 (res_op, seq, valueize, type, captures, MIN_EXPR, BIT_AND_EXPR))
	      return true;
	  }
        }
    }
  return false;
}

bool
gimple_simplify_LROTATE_EXPR (gimple_match_op *res_op, gimple_seq *seq,
                 tree (*valueize)(tree) ATTRIBUTE_UNUSED,
                 code_helper ARG_UNUSED (code), tree ARG_UNUSED (type), tree _p0, tree _p1)
{
  const bool debug_dump = dump_file && (dump_flags & TDF_FOLDING);
  if (integer_all_onesp (_p0))
    {
      {
	tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
	if (gimple_simplify_607 (res_op, seq, valueize, type, captures, LROTATE_EXPR))
	  return true;
      }
    }
  if (integer_zerop (_p1))
    {
      {
	tree captures[1] ATTRIBUTE_UNUSED = { _p0 };
	if (gimple_simplify_401 (res_op, seq, valueize, type, captures, LROTATE_EXPR))
	  return true;
      }
    }
  if (integer_zerop (_p0))
    {
      {
	tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
	if (gimple_simplify_402 (res_op, seq, valueize, type, captures, LROTATE_EXPR))
	  return true;
      }
    }
  switch (TREE_CODE (_p1))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p1))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case CONSTRUCTOR:
	        {
		  {
		    tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
		    if (gimple_simplify_404 (res_op, seq, valueize, type, captures, LROTATE_EXPR))
		      return true;
		  }
	          break;
	        }
	      case MINUS_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  switch (TREE_CODE (_q30))
		    {
		    case INTEGER_CST:
		      {
			{
			  tree captures[4] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31 };
			  if (gimple_simplify_608 (res_op, seq, valueize, type, captures, LROTATE_EXPR, RROTATE_EXPR))
			    return true;
			}
		        break;
		      }
		    default:;
		    }
	          break;
	        }
	      default:;
	      }
        }
      break;
    case VECTOR_CST:
      {
	{
	  tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
	  if (gimple_simplify_403 (res_op, seq, valueize, type, captures, LROTATE_EXPR))
	    return true;
	}
        break;
      }
    case INTEGER_CST:
      {
	{
	  tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
	  gimple_seq *lseq = seq;
	  if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2568;
	  {
	    res_op->set_op (RROTATE_EXPR, type, 2);
	    res_op->ops[0] = captures[0];
	    res_op->ops[1] =  const_binop (MINUS_EXPR, TREE_TYPE (captures[1]),
 build_int_cst (TREE_TYPE (captures[1]),
 element_precision (type)), captures[1]);
	    res_op->resimplify (lseq, valueize);
	    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1184, __FILE__, __LINE__, true);
	    return true;
	  }
next_after_fail2568:;
	}
        break;
      }
    default:;
    }
  switch (TREE_CODE (_p0))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p0))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case LROTATE_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  switch (TREE_CODE (_q21))
		    {
		    case INTEGER_CST:
		      {
			switch (TREE_CODE (_p1))
			  {
			  case INTEGER_CST:
			    {
			      {
				tree captures[3] ATTRIBUTE_UNUSED = { _q20, _q21, _p1 };
				if (gimple_simplify_406 (res_op, seq, valueize, type, captures, LROTATE_EXPR))
				  return true;
			      }
			      break;
			    }
		          default:;
		          }
		        break;
		      }
		    default:;
		    }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  return false;
}

bool
gimple_simplify_UNGE_EXPR (gimple_match_op *res_op, gimple_seq *seq,
                 tree (*valueize)(tree) ATTRIBUTE_UNUSED,
                 code_helper ARG_UNUSED (code), tree ARG_UNUSED (type), tree _p0, tree _p1)
{
  const bool debug_dump = dump_file && (dump_flags & TDF_FOLDING);
  switch (TREE_CODE (_p0))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p0))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case VEC_COND_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  tree _q22 = gimple_assign_rhs3 (_a1);
		  _q22 = do_valueize (valueize, _q22);
		  switch (TREE_CODE (_p1))
		    {
		    case SSA_NAME:
		      if (gimple *_d2 = get_def (valueize, _p1))
		        {
			  if (gassign *_a2 = dyn_cast <gassign *> (_d2))
			    switch (gimple_assign_rhs_code (_a2))
			      {
			      case VEC_COND_EXPR:
			        {
				  tree _q60 = gimple_assign_rhs1 (_a2);
				  _q60 = do_valueize (valueize, _q60);
				  tree _q61 = gimple_assign_rhs2 (_a2);
				  _q61 = do_valueize (valueize, _q61);
				  tree _q62 = gimple_assign_rhs3 (_a2);
				  _q62 = do_valueize (valueize, _q62);
				  if ((_q60 == _q20 && ! TREE_SIDE_EFFECTS (_q60)) || (operand_equal_p (_q60, _q20, 0) && types_match (_q60, _q20)))
				    {
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _q20, _q21, _q22, _p1, _q61, _q62 };
					if (VECTOR_TYPE_P (type)
 && (TREE_CODE_CLASS (UNGE_EXPR) != tcc_comparison
 || types_match (type, TREE_TYPE (captures[2]))
 || expand_vec_cond_expr_p (type, TREE_TYPE (captures[1]))
 || (optimize_vectors_before_lowering_p ()
 && !expand_vec_cond_expr_p (TREE_TYPE (captures[2]), TREE_TYPE (captures[1]))))
)
					  {
					    gimple_seq *lseq = seq;
					    if (lseq
					        && (!single_use (captures[0])
					            || !single_use (captures[4])))
					      lseq = NULL;
					    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2589;
					    {
					      res_op->set_op (VEC_COND_EXPR, type, 3);
					      res_op->ops[0] = captures[1];
					      {
						tree _o1[2], _r1;
						_o1[0] = captures[2];
						_o1[1] = captures[5];
						gimple_match_op tem_op (res_op->cond.any_else (), UNGE_EXPR, type, _o1[0], _o1[1]);
						tem_op.resimplify (NULL, valueize);
						_r1 = maybe_push_res_to_seq (&tem_op, NULL);
						if (!_r1) goto next_after_fail2589;
						res_op->ops[1] = _r1;
					      }
					      {
						tree _o1[2], _r1;
						_o1[0] = captures[3];
						_o1[1] = captures[6];
						gimple_match_op tem_op (res_op->cond.any_else (), UNGE_EXPR, type, _o1[0], _o1[1]);
						tem_op.resimplify (NULL, valueize);
						_r1 = maybe_push_res_to_seq (&tem_op, NULL);
						if (!_r1) goto next_after_fail2589;
						res_op->ops[2] = _r1;
					      }
					      res_op->resimplify (lseq, valueize);
					      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1022, __FILE__, __LINE__, true);
					      return true;
					    }
next_after_fail2589:;
					  }
				      }
				    }
			          break;
			        }
			      default:;
			      }
		        }
		      break;
		    default:;
		    }
		  {
		    tree captures[5] ATTRIBUTE_UNUSED = { _p0, _q20, _q21, _q22, _p1 };
		    if (VECTOR_TYPE_P (type)
 && (TREE_CODE_CLASS (UNGE_EXPR) != tcc_comparison
 || types_match (type, TREE_TYPE (captures[2]))
 || expand_vec_cond_expr_p (type, TREE_TYPE (captures[1]))
 || (optimize_vectors_before_lowering_p ()
 && !expand_vec_cond_expr_p (TREE_TYPE (captures[2]), TREE_TYPE (captures[1]))))
)
		      {
			gimple_seq *lseq = seq;
			if (lseq
			    && (!single_use (captures[0])))
			  lseq = NULL;
			if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2590;
			{
			  res_op->set_op (VEC_COND_EXPR, type, 3);
			  res_op->ops[0] = captures[1];
			  {
			    tree _o1[2], _r1;
			    _o1[0] = captures[2];
			    _o1[1] = captures[4];
			    gimple_match_op tem_op (res_op->cond.any_else (), UNGE_EXPR, type, _o1[0], _o1[1]);
			    tem_op.resimplify (NULL, valueize);
			    _r1 = maybe_push_res_to_seq (&tem_op, NULL);
			    if (!_r1) goto next_after_fail2590;
			    res_op->ops[1] = _r1;
			  }
			  {
			    tree _o1[2], _r1;
			    _o1[0] = captures[3];
			    _o1[1] = captures[4];
			    gimple_match_op tem_op (res_op->cond.any_else (), UNGE_EXPR, type, _o1[0], _o1[1]);
			    tem_op.resimplify (NULL, valueize);
			    _r1 = maybe_push_res_to_seq (&tem_op, NULL);
			    if (!_r1) goto next_after_fail2590;
			    res_op->ops[2] = _r1;
			  }
			  res_op->resimplify (lseq, valueize);
			  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1023, __FILE__, __LINE__, true);
			  return true;
			}
next_after_fail2590:;
		      }
		  }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  switch (TREE_CODE (_p1))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p1))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case VEC_COND_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  tree _q32 = gimple_assign_rhs3 (_a1);
		  _q32 = do_valueize (valueize, _q32);
		  {
		    tree captures[5] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _q32 };
		    if (VECTOR_TYPE_P (type)
 && (TREE_CODE_CLASS (UNGE_EXPR) != tcc_comparison
 || types_match (type, TREE_TYPE (captures[3]))
 || expand_vec_cond_expr_p (type, TREE_TYPE (captures[2]))
 || (optimize_vectors_before_lowering_p ()
 && !expand_vec_cond_expr_p (TREE_TYPE (captures[3]), TREE_TYPE (captures[2]))))
)
		      {
			gimple_seq *lseq = seq;
			if (lseq
			    && (!single_use (captures[1])))
			  lseq = NULL;
			if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2591;
			{
			  res_op->set_op (VEC_COND_EXPR, type, 3);
			  res_op->ops[0] = captures[2];
			  {
			    tree _o1[2], _r1;
			    _o1[0] = captures[0];
			    _o1[1] = captures[3];
			    gimple_match_op tem_op (res_op->cond.any_else (), UNGE_EXPR, type, _o1[0], _o1[1]);
			    tem_op.resimplify (NULL, valueize);
			    _r1 = maybe_push_res_to_seq (&tem_op, NULL);
			    if (!_r1) goto next_after_fail2591;
			    res_op->ops[1] = _r1;
			  }
			  {
			    tree _o1[2], _r1;
			    _o1[0] = captures[0];
			    _o1[1] = captures[4];
			    gimple_match_op tem_op (res_op->cond.any_else (), UNGE_EXPR, type, _o1[0], _o1[1]);
			    tem_op.resimplify (NULL, valueize);
			    _r1 = maybe_push_res_to_seq (&tem_op, NULL);
			    if (!_r1) goto next_after_fail2591;
			    res_op->ops[2] = _r1;
			  }
			  res_op->resimplify (lseq, valueize);
			  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1024, __FILE__, __LINE__, true);
			  return true;
			}
next_after_fail2591:;
		      }
		  }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  if ((_p1 == _p0 && ! TREE_SIDE_EFFECTS (_p1)) || (operand_equal_p (_p1, _p0, 0) && types_match (_p1, _p0)))
    {
      {
	tree captures[1] ATTRIBUTE_UNUSED = { _p0 };
	if (gimple_simplify_636 (res_op, seq, valueize, type, captures, UNGE_EXPR))
	  return true;
      }
    }
  switch (TREE_CODE (_p0))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p0))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case FLOAT_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  switch (TREE_CODE (_p1))
		    {
		    case SSA_NAME:
		      if (gimple *_d2 = get_def (valueize, _p1))
		        {
			  if (gassign *_a2 = dyn_cast <gassign *> (_d2))
			    switch (gimple_assign_rhs_code (_a2))
			      {
			      case FLOAT_EXPR:
			        {
				  tree _q40 = gimple_assign_rhs1 (_a2);
				  _q40 = do_valueize (valueize, _q40);
				  {
				    tree captures[3] ATTRIBUTE_UNUSED = { _p0, _q20, _q40 };
				    if (gimple_simplify_275 (res_op, seq, valueize, type, captures, UNGE_EXPR, GE_EXPR))
				      return true;
				  }
			          break;
			        }
			      default:;
			      }
		        }
		      break;
		    default:;
		    }
	          break;
	        }
	      case NEGATE_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  switch (TREE_CODE (_p1))
		    {
		    case SSA_NAME:
		      if (gimple *_d2 = get_def (valueize, _p1))
		        {
			  if (gassign *_a2 = dyn_cast <gassign *> (_d2))
			    switch (gimple_assign_rhs_code (_a2))
			      {
			      case NEGATE_EXPR:
			        {
				  tree _q40 = gimple_assign_rhs1 (_a2);
				  _q40 = do_valueize (valueize, _q40);
				  {
				    tree captures[2] ATTRIBUTE_UNUSED = { _q20, _q40 };
				    if (gimple_simplify_278 (res_op, seq, valueize, type, captures, UNGE_EXPR, UNLE_EXPR))
				      return true;
				  }
			          break;
			        }
			      default:;
			      }
		        }
		      break;
		    default:;
		    }
		if (CONSTANT_CLASS_P (_p1))
		  {
		    {
		      tree captures[2] ATTRIBUTE_UNUSED = { _q20, _p1 };
		      if (gimple_simplify_279 (res_op, seq, valueize, type, captures, UNGE_EXPR, UNLE_EXPR))
		        return true;
		    }
		  }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  switch (TREE_CODE (_p1))
    {
    case REAL_CST:
      {
	{
	  tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
	  if (gimple_simplify_634 (res_op, seq, valueize, type, captures, UNGE_EXPR))
	    return true;
	}
        break;
      }
    default:;
    }
  return false;
}

bool
gimple_simplify_CFN_BUILT_IN_POWF32 (gimple_match_op *res_op, gimple_seq *seq,
                 tree (*valueize)(tree) ATTRIBUTE_UNUSED,
                 code_helper ARG_UNUSED (code), tree ARG_UNUSED (type), tree _p0, tree _p1)
{
  const bool debug_dump = dump_file && (dump_flags & TDF_FOLDING);
  switch (TREE_CODE (_p0))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p0))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case RDIV_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  if (real_onep (_q20))
		    {
		      {
			tree captures[4] ATTRIBUTE_UNUSED = { _p0, _q20, _q21, _p1 };
			if (gimple_simplify_428 (res_op, seq, valueize, type, captures, CFN_BUILT_IN_POWF32))
			  return true;
		      }
		    }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
if (real_zerop (_p0))
  {
    {
      tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
      if (gimple_simplify_429 (res_op, seq, valueize, type, captures, CFN_BUILT_IN_POWF32))
        return true;
    }
  }
  return false;
}

bool
gimple_simplify_CFN_BUILT_IN_POWF128X (gimple_match_op *res_op, gimple_seq *seq,
                 tree (*valueize)(tree) ATTRIBUTE_UNUSED,
                 code_helper ARG_UNUSED (code), tree ARG_UNUSED (type), tree _p0, tree _p1)
{
  const bool debug_dump = dump_file && (dump_flags & TDF_FOLDING);
  switch (TREE_CODE (_p0))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p0))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case RDIV_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  if (real_onep (_q20))
		    {
		      {
			tree captures[4] ATTRIBUTE_UNUSED = { _p0, _q20, _q21, _p1 };
			if (gimple_simplify_428 (res_op, seq, valueize, type, captures, CFN_BUILT_IN_POWF128X))
			  return true;
		      }
		    }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
if (real_zerop (_p0))
  {
    {
      tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
      if (gimple_simplify_429 (res_op, seq, valueize, type, captures, CFN_BUILT_IN_POWF128X))
        return true;
    }
  }
  return false;
}

bool
gimple_simplify_CFN_BUILT_IN_SCALBNF (gimple_match_op *res_op, gimple_seq *seq,
                 tree (*valueize)(tree) ATTRIBUTE_UNUSED,
                 code_helper ARG_UNUSED (code), tree ARG_UNUSED (type), tree _p0, tree _p1)
{
  const bool debug_dump = dump_file && (dump_flags & TDF_FOLDING);
  if (real_zerop (_p0))
    {
      {
	tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
	if (gimple_simplify_650 (res_op, seq, valueize, type, captures))
	  return true;
      }
    }
  if (integer_zerop (_p1))
    {
      {
	tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
	if (gimple_simplify_651 (res_op, seq, valueize, type, captures))
	  return true;
      }
    }
  switch (TREE_CODE (_p0))
    {
    case REAL_CST:
      {
	{
	  tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
	  if (!real_isfinite (TREE_REAL_CST_PTR (captures[0]))
)
	    {
	      gimple_seq *lseq = seq;
	      if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2603;
	      {
		tree tem;
		tem = captures[0];
		res_op->set_value (tem);
		if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1191, __FILE__, __LINE__, true);
		return true;
	      }
next_after_fail2603:;
	    }
	}
        break;
      }
    default:;
    }
  return false;
}

bool
gimple_simplify_CFN_BUILT_IN_SCALBLNL (gimple_match_op *res_op, gimple_seq *seq,
                 tree (*valueize)(tree) ATTRIBUTE_UNUSED,
                 code_helper ARG_UNUSED (code), tree ARG_UNUSED (type), tree _p0, tree _p1)
{
  const bool debug_dump = dump_file && (dump_flags & TDF_FOLDING);
  if (real_zerop (_p0))
    {
      {
	tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
	if (gimple_simplify_650 (res_op, seq, valueize, type, captures))
	  return true;
      }
    }
  if (integer_zerop (_p1))
    {
      {
	tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
	if (gimple_simplify_651 (res_op, seq, valueize, type, captures))
	  return true;
      }
    }
  switch (TREE_CODE (_p0))
    {
    case REAL_CST:
      {
	{
	  tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
	  if (!real_isfinite (TREE_REAL_CST_PTR (captures[0]))
)
	    {
	      gimple_seq *lseq = seq;
	      if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2608;
	      {
		tree tem;
		tem = captures[0];
		res_op->set_value (tem);
		if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1191, __FILE__, __LINE__, true);
		return true;
	      }
next_after_fail2608:;
	    }
	}
        break;
      }
    default:;
    }
  return false;
}

bool
gimple_simplify_BIT_FIELD_REF (gimple_match_op *res_op, gimple_seq *seq,
                 tree (*valueize)(tree) ATTRIBUTE_UNUSED,
                 code_helper ARG_UNUSED (code), tree ARG_UNUSED (type), tree _p0, tree _p1, tree _p2)
{
  const bool debug_dump = dump_file && (dump_flags & TDF_FOLDING);
  switch (TREE_CODE (_p0))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p0))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case BIT_FIELD_REF:
	        {
		  tree _q20 = TREE_OPERAND (gimple_assign_rhs1 (_a1), 0);
		  if ((TREE_CODE (_q20) == SSA_NAME
		       || is_gimple_min_invariant (_q20)))
		    {
		      _q20 = do_valueize (valueize, _q20);
		      tree _q21 = TREE_OPERAND (gimple_assign_rhs1 (_a1), 1);
		      if ((TREE_CODE (_q21) == SSA_NAME
		           || is_gimple_min_invariant (_q21)))
		        {
			  _q21 = do_valueize (valueize, _q21);
			  tree _q22 = TREE_OPERAND (gimple_assign_rhs1 (_a1), 2);
			  if ((TREE_CODE (_q22) == SSA_NAME
			       || is_gimple_min_invariant (_q22)))
			    {
			      _q22 = do_valueize (valueize, _q22);
			      {
				tree captures[5] ATTRIBUTE_UNUSED = { _q20, _q21, _q22, _p1, _p2 };
				gimple_seq *lseq = seq;
				if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2807;
				{
				  res_op->set_op (BIT_FIELD_REF, type, 3);
				  res_op->ops[0] = captures[0];
				  res_op->ops[1] = captures[3];
				  res_op->ops[2] =  const_binop (PLUS_EXPR, bitsizetype, captures[2], captures[4]);
				  res_op->resimplify (lseq, valueize);
				  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1234, __FILE__, __LINE__, true);
				  return true;
				}
next_after_fail2807:;
			      }
			    }
		        }
		    }
	          break;
	        }
	      case VIEW_CONVERT_EXPR:
	        {
		  tree _q20 = TREE_OPERAND (gimple_assign_rhs1 (_a1), 0);
		  if ((TREE_CODE (_q20) == SSA_NAME
		       || is_gimple_min_invariant (_q20)))
		    {
		      _q20 = do_valueize (valueize, _q20);
		      {
			tree captures[3] ATTRIBUTE_UNUSED = { _q20, _p1, _p2 };
			if (! INTEGRAL_TYPE_P (TREE_TYPE (captures[0]))
 || type_has_mode_precision_p (TREE_TYPE (captures[0]))
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2808;
			    {
			      res_op->set_op (BIT_FIELD_REF, type, 3);
			      res_op->ops[0] = captures[0];
			      res_op->ops[1] = captures[1];
			      res_op->ops[2] = captures[2];
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1235, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2808:;
			  }
		      }
		    }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  if (integer_zerop (_p2))
    {
      {
	tree captures[2] ATTRIBUTE_UNUSED = { _p0, _p1 };
	if (tree_int_cst_equal (captures[1], TYPE_SIZE (TREE_TYPE (captures[0])))
)
	  {
	    gimple_seq *lseq = seq;
	    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2809;
	    {
	      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
	      res_op->ops[0] = captures[0];
	      res_op->resimplify (lseq, valueize);
	      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1236, __FILE__, __LINE__, true);
	      return true;
	    }
next_after_fail2809:;
	  }
      }
    }
  {
    tree captures[3] ATTRIBUTE_UNUSED = { _p0, _p1, _p2 };
    if (TREE_CODE (TREE_TYPE (captures[0])) == COMPLEX_TYPE
 && tree_int_cst_equal (captures[1], TYPE_SIZE (TREE_TYPE (TREE_TYPE (captures[0]))))
)
      {
	if (integer_zerop (captures[2])
)
	  {
	    gimple_seq *lseq = seq;
	    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2810;
	    {
	      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
	      {
		tree _o1[1], _r1;
		_o1[0] = captures[0];
		gimple_match_op tem_op (res_op->cond.any_else (), REALPART_EXPR, TREE_TYPE (TREE_TYPE (_o1[0])), _o1[0]);
		tem_op.resimplify (lseq, valueize);
		_r1 = maybe_push_res_to_seq (&tem_op, lseq);
		if (!_r1) goto next_after_fail2810;
		res_op->ops[0] = _r1;
	      }
	      res_op->resimplify (lseq, valueize);
	      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1237, __FILE__, __LINE__, true);
	      return true;
	    }
next_after_fail2810:;
	  }
	else
	  {
	    if (tree_int_cst_equal (captures[2], TYPE_SIZE (TREE_TYPE (TREE_TYPE (captures[0]))))
)
	      {
		gimple_seq *lseq = seq;
		if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2811;
		{
		  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
		  {
		    tree _o1[1], _r1;
		    _o1[0] = captures[0];
		    gimple_match_op tem_op (res_op->cond.any_else (), IMAGPART_EXPR, TREE_TYPE (TREE_TYPE (_o1[0])), _o1[0]);
		    tem_op.resimplify (lseq, valueize);
		    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
		    if (!_r1) goto next_after_fail2811;
		    res_op->ops[0] = _r1;
		  }
		  res_op->resimplify (lseq, valueize);
		  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1238, __FILE__, __LINE__, true);
		  return true;
		}
next_after_fail2811:;
	      }
	  }
      }
    else
      {
	if (INTEGRAL_TYPE_P (TREE_TYPE (captures[0]))
 && INTEGRAL_TYPE_P (type)
 && (!
1
 || is_gimple_reg (captures[0]))
 && ((compare_tree_int (captures[1], TYPE_PRECISION (TREE_TYPE (captures[0]))) == 0
 && integer_zerop (captures[2]))
 || (BYTES_BIG_ENDIAN == WORDS_BIG_ENDIAN
 && canonicalize_math_after_vectorization_p ()
 && TYPE_PRECISION (TREE_TYPE (captures[0])) % BITS_PER_UNIT == 0
 && TYPE_PRECISION (type) % BITS_PER_UNIT == 0
 && compare_tree_int (captures[2], (BYTES_BIG_ENDIAN
 ? (TYPE_PRECISION (TREE_TYPE (captures[0]))
 - TYPE_PRECISION (type))
 : 0)) == 0))
)
	  {
	    gimple_seq *lseq = seq;
	    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2812;
	    {
	      res_op->set_op (NOP_EXPR, type, 1);
	      res_op->ops[0] = captures[0];
	      res_op->resimplify (lseq, valueize);
	      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1239, __FILE__, __LINE__, true);
	      return true;
	    }
next_after_fail2812:;
	  }
      }
  }
  switch (TREE_CODE (_p0))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p0))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case CONSTRUCTOR:
	        {
		  {
		    tree captures[3] ATTRIBUTE_UNUSED = { _p0, _p1, _p2 };
		    if (VECTOR_TYPE_P (TREE_TYPE (captures[0]))
 && tree_fits_uhwi_p (TYPE_SIZE (type))
 && ((tree_to_uhwi (TYPE_SIZE (type))
 == tree_to_uhwi (TYPE_SIZE (TREE_TYPE (TREE_TYPE (captures[0])))))
 || (VECTOR_TYPE_P (type)
 && (tree_to_uhwi (TYPE_SIZE (TREE_TYPE (type)))
 == tree_to_uhwi (TYPE_SIZE (TREE_TYPE (TREE_TYPE (captures[0])))))))
)
		      {
			{
 tree ctor = (TREE_CODE (captures[0]) == SSA_NAME
 ? gimple_assign_rhs1 (SSA_NAME_DEF_STMT (captures[0])) : captures[0]);
 tree eltype = TREE_TYPE (TREE_TYPE (ctor));
 unsigned HOST_WIDE_INT width = tree_to_uhwi (TYPE_SIZE (eltype));
 unsigned HOST_WIDE_INT n = tree_to_uhwi (captures[1]);
 unsigned HOST_WIDE_INT idx = tree_to_uhwi (captures[2]);
			    if (n != 0
 && (idx % width) == 0
 && (n % width) == 0
 && known_le ((idx + n) / width,
 TYPE_VECTOR_SUBPARTS (TREE_TYPE (ctor)))
)
			      {
				{
 idx = idx / width;
 n = n / width;
 poly_uint64 k = 1;
 if (CONSTRUCTOR_NELTS (ctor) != 0)
 {
 tree cons_elem = TREE_TYPE (CONSTRUCTOR_ELT (ctor, 0)->value);
 if (TREE_CODE (cons_elem) == VECTOR_TYPE)
 k = TYPE_VECTOR_SUBPARTS (cons_elem);
 }
 unsigned HOST_WIDE_INT elt, count, const_k;
				    if (multiple_p (idx, k, &elt) && multiple_p (n, k, &count)
)
				      {
					if (CONSTRUCTOR_NELTS (ctor) == 0
)
					  {
					    gimple_seq *lseq = seq;
					    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2813;
					    {
					      tree tem;
					      tem =  build_zero_cst (type);
					      res_op->set_value (tem);
					      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1240, __FILE__, __LINE__, true);
					      return true;
					    }
next_after_fail2813:;
					  }
					else
					  {
					    if (count == 1
)
					      {
						if (elt < CONSTRUCTOR_NELTS (ctor)
)
						  {
						    gimple_seq *lseq = seq;
						    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2814;
						    {
						      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						      res_op->ops[0] =  CONSTRUCTOR_ELT (ctor, elt)->value;
						      res_op->resimplify (lseq, valueize);
						      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1241, __FILE__, __LINE__, true);
						      return true;
						    }
next_after_fail2814:;
						  }
						else
						  {
						    gimple_seq *lseq = seq;
						    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2815;
						    {
						      tree tem;
						      tem =  build_zero_cst (type);
						      res_op->set_value (tem);
						      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1242, __FILE__, __LINE__, true);
						      return true;
						    }
next_after_fail2815:;
						  }
					      }
					    else
					      {
						if (single_use (captures[0])
)
						  {
						    {
 vec<constructor_elt, va_gc> *vals;
 vec_alloc (vals, count);
 bool constant_p = true;
 tree res;
 for (unsigned i = 0;
 i < count && elt + i < CONSTRUCTOR_NELTS (ctor); ++i)
 {
 tree e = CONSTRUCTOR_ELT (ctor, elt + i)->value;
 CONSTRUCTOR_APPEND_ELT (vals, NULL_TREE, e);
 if (!CONSTANT_CLASS_P (e))
 constant_p = false;
 }
 tree evtype = (types_match (TREE_TYPE (type),
 TREE_TYPE (TREE_TYPE (ctor)))
 ? type
 : build_vector_type (TREE_TYPE (TREE_TYPE (ctor)),
 count * k));
 res = (constant_p ? build_vector_from_ctor (evtype, vals)
 : (
1
 ? NULL_TREE : build_constructor (evtype, vals)));
							if (res
)
							  {
							    gimple_seq *lseq = seq;
							    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2816;
							    {
							      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
							      res_op->ops[0] =  res;
							      res_op->resimplify (lseq, valueize);
							      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1243, __FILE__, __LINE__, true);
							      return true;
							    }
next_after_fail2816:;
							  }
						    }
						  }
					      }
					  }
				      }
				    else
				      {
					if (k.is_constant (&const_k)
 && idx + n <= (idx / const_k + 1) * const_k
)
					  {
					    if (CONSTRUCTOR_NELTS (ctor) <= idx / const_k
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2817;
						{
						  tree tem;
						  tem =  build_zero_cst (type);
						  res_op->set_value (tem);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1244, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2817:;
					      }
					    else
					      {
						if (n == const_k
)
						  {
						    gimple_seq *lseq = seq;
						    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2818;
						    {
						      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						      res_op->ops[0] =  CONSTRUCTOR_ELT (ctor, idx / const_k)->value;
						      res_op->resimplify (lseq, valueize);
						      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1245, __FILE__, __LINE__, true);
						      return true;
						    }
next_after_fail2818:;
						  }
						else
						  {
						    gimple_seq *lseq = seq;
						    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2819;
						    {
						      res_op->set_op (BIT_FIELD_REF, type, 3);
						      res_op->ops[0] =  CONSTRUCTOR_ELT (ctor, idx / const_k)->value;
						      res_op->ops[1] = captures[1];
						      res_op->ops[2] =  bitsize_int ((idx % const_k) * width);
						      res_op->resimplify (lseq, valueize);
						      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1246, __FILE__, __LINE__, true);
						      return true;
						    }
next_after_fail2819:;
						  }
					      }
					  }
				      }
				}
			      }
			}
		      }
		  }
	          break;
	        }
	      case VEC_PERM_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  tree _q22 = gimple_assign_rhs3 (_a1);
		  _q22 = do_valueize (valueize, _q22);
		  switch (TREE_CODE (_q22))
		    {
		    case VECTOR_CST:
		      {
			{
			  tree captures[6] ATTRIBUTE_UNUSED = { _p0, _q20, _q21, _q22, _p1, _p2 };
			  {
 tree elem_type = TREE_TYPE (TREE_TYPE (captures[0]));
 poly_uint64 elem_size = tree_to_poly_uint64 (TYPE_SIZE (elem_type));
 poly_uint64 size = tree_to_poly_uint64 (TYPE_SIZE (type));
 unsigned HOST_WIDE_INT nelts, idx;
 unsigned HOST_WIDE_INT nelts_op = 0;
			      if (constant_multiple_p (tree_to_poly_uint64 (captures[5]), elem_size, &idx)
 && VECTOR_CST_NELTS (captures[3]).is_constant (&nelts)
 && (known_eq (size, elem_size)
 || (constant_multiple_p (size, elem_size, &nelts_op)
 && pow2p_hwi (nelts_op)))
)
				{
				  {
 bool ok = true;
 if (known_eq (size, elem_size))
 idx = TREE_INT_CST_LOW (VECTOR_CST_ELT (captures[3], idx)) % (2 * nelts);
 else
 {
 unsigned start
 = TREE_INT_CST_LOW (vector_cst_elt (captures[3], idx)) % (2 * nelts);
 unsigned end
 = (TREE_INT_CST_LOW (vector_cst_elt (captures[3], idx + nelts_op - 1))
 % (2 * nelts));
 if ((start < nelts) != (end < nelts))
 ok = false;
 else
 for (unsigned HOST_WIDE_INT i = 1; i != nelts_op; i++)
 {
 if ((TREE_INT_CST_LOW (vector_cst_elt (captures[3], idx + i))
 % (2 * nelts) - 1)
 != (TREE_INT_CST_LOW (vector_cst_elt (captures[3], idx + i - 1))
 % (2 * nelts)))
 {
 ok = false;
 break;
 }
 }
 if (start % nelts_op)
 ok = false;
 idx = start;
 }
				      if (ok
)
					{
					  if (idx < nelts
)
					    {
					      gimple_seq *lseq = seq;
					      if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2820;
					      {
						res_op->set_op (BIT_FIELD_REF, type, 3);
						res_op->ops[0] = captures[1];
						res_op->ops[1] = captures[4];
						res_op->ops[2] =  bitsize_int (idx * elem_size);
						res_op->resimplify (lseq, valueize);
						if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1247, __FILE__, __LINE__, true);
						return true;
					      }
next_after_fail2820:;
					    }
					  else
					    {
					      gimple_seq *lseq = seq;
					      if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2821;
					      {
						res_op->set_op (BIT_FIELD_REF, type, 3);
						res_op->ops[0] = captures[2];
						res_op->ops[1] = captures[4];
						res_op->ops[2] =  bitsize_int ((idx - nelts) * elem_size);
						res_op->resimplify (lseq, valueize);
						if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1248, __FILE__, __LINE__, true);
						return true;
					      }
next_after_fail2821:;
					    }
					}
				  }
				}
			  }
			}
		        break;
		      }
		    default:;
		    }
	          break;
	        }
	      case BIT_INSERT_EXPR:
	        {
		  tree _q20 = gimple_assign_rhs1 (_a1);
		  _q20 = do_valueize (valueize, _q20);
		  tree _q21 = gimple_assign_rhs2 (_a1);
		  _q21 = do_valueize (valueize, _q21);
		  tree _q22 = gimple_assign_rhs3 (_a1);
		  _q22 = do_valueize (valueize, _q22);
		  {
		    tree captures[5] ATTRIBUTE_UNUSED = { _q20, _q21, _q22, _p1, _p2 };
		    {
 unsigned HOST_WIDE_INT isize;
 if (INTEGRAL_TYPE_P (TREE_TYPE (captures[1])))
 isize = TYPE_PRECISION (TREE_TYPE (captures[1]));
 else
 isize = tree_to_uhwi (TYPE_SIZE (TREE_TYPE (captures[1])));
			if ((!INTEGRAL_TYPE_P (TREE_TYPE (captures[1]))
 || type_has_mode_precision_p (TREE_TYPE (captures[1])))
 && wi::leu_p (wi::to_wide (captures[2]), wi::to_wide (captures[4]))
 && wi::leu_p (wi::to_wide (captures[4]) + wi::to_wide (captures[3]),
 wi::to_wide (captures[2]) + isize)
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2822;
			    {
			      res_op->set_op (BIT_FIELD_REF, type, 3);
			      res_op->ops[0] = captures[1];
			      res_op->ops[1] = captures[3];
			      res_op->ops[2] =  wide_int_to_tree (bitsizetype,
 wi::to_wide (captures[4])
 - wi::to_wide (captures[2]));
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1249, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2822:;
			  }
			else
			  {
			    if (wi::eq_p (wi::to_wide (captures[2]), wi::to_wide (captures[4]))
 && compare_tree_int (captures[3], isize) == 0
)
			      {
				gimple_seq *lseq = seq;
				if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2823;
				{
				  res_op->set_op (NOP_EXPR, type, 1);
				  res_op->ops[0] = captures[1];
				  res_op->resimplify (lseq, valueize);
				  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1250, __FILE__, __LINE__, true);
				  return true;
				}
next_after_fail2823:;
			      }
			    else
			      {
				if (wi::geu_p (wi::to_wide (captures[2]),
 wi::to_wide (captures[4]) + wi::to_wide (captures[3]))
 || wi::geu_p (wi::to_wide (captures[4]),
 wi::to_wide (captures[2]) + isize)
)
				  {
				    gimple_seq *lseq = seq;
				    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2824;
				    {
				      res_op->set_op (BIT_FIELD_REF, type, 3);
				      res_op->ops[0] = captures[0];
				      res_op->ops[1] = captures[3];
				      res_op->ops[2] = captures[4];
				      res_op->resimplify (lseq, valueize);
				      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1251, __FILE__, __LINE__, true);
				      return true;
				    }
next_after_fail2824:;
				  }
			      }
			  }
		    }
		  }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  return false;
}

bool
gimple_simplify (gimple_match_op *res_op, gimple_seq *seq,
                 tree (*valueize)(tree) ATTRIBUTE_UNUSED,
                 code_helper code, const tree type, tree _p0, tree _p1, tree _p2)
{
  switch (code.get_rep())
    {
    case COND_EXPR:
      return gimple_simplify_COND_EXPR (res_op, seq, valueize, code, type, _p0, _p1, _p2);
    case VEC_COND_EXPR:
      return gimple_simplify_VEC_COND_EXPR (res_op, seq, valueize, code, type, _p0, _p1, _p2);
    case BIT_FIELD_REF:
      return gimple_simplify_BIT_FIELD_REF (res_op, seq, valueize, code, type, _p0, _p1, _p2);
    case BIT_INSERT_EXPR:
      return gimple_simplify_BIT_INSERT_EXPR (res_op, seq, valueize, code, type, _p0, _p1, _p2);
    case -CFN_BUILT_IN_FMAF:
      return gimple_simplify_CFN_BUILT_IN_FMAF (res_op, seq, valueize, code, type, _p0, _p1, _p2);
    case -CFN_BUILT_IN_FMA:
      return gimple_simplify_CFN_BUILT_IN_FMA (res_op, seq, valueize, code, type, _p0, _p1, _p2);
    case -CFN_BUILT_IN_FMAL:
      return gimple_simplify_CFN_BUILT_IN_FMAL (res_op, seq, valueize, code, type, _p0, _p1, _p2);
    case -CFN_FMA:
      return gimple_simplify_CFN_FMA (res_op, seq, valueize, code, type, _p0, _p1, _p2);
    case -CFN_FMS:
      return gimple_simplify_CFN_FMS (res_op, seq, valueize, code, type, _p0, _p1, _p2);
    case -CFN_FNMA:
      return gimple_simplify_CFN_FNMA (res_op, seq, valueize, code, type, _p0, _p1, _p2);
    case -CFN_FNMS:
      return gimple_simplify_CFN_FNMS (res_op, seq, valueize, code, type, _p0, _p1, _p2);
    case -CFN_VCOND_MASK_LEN:
      return gimple_simplify_CFN_VCOND_MASK_LEN (res_op, seq, valueize, code, type, _p0, _p1, _p2);
    case VEC_PERM_EXPR:
      return gimple_simplify_VEC_PERM_EXPR (res_op, seq, valueize, code, type, _p0, _p1, _p2);
    default:;
    }
  return false;
}

bool
gimple_simplify_CFN_COND_ADD (gimple_match_op *res_op, gimple_seq *seq,
                 tree (*valueize)(tree) ATTRIBUTE_UNUSED,
                 code_helper ARG_UNUSED (code), tree ARG_UNUSED (type), tree _p0, tree _p1, tree _p2, tree _p3)
{
  const bool debug_dump = dump_file && (dump_flags & TDF_FOLDING);
  switch (TREE_CODE (_p2))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p2))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case VEC_COND_EXPR:
	        {
		  tree _q40 = gimple_assign_rhs1 (_a1);
		  _q40 = do_valueize (valueize, _q40);
		  tree _q41 = gimple_assign_rhs2 (_a1);
		  _q41 = do_valueize (valueize, _q41);
		  tree _q42 = gimple_assign_rhs3 (_a1);
		  _q42 = do_valueize (valueize, _q42);
		  if (zerop (_q42))
		    {
		      if ((_p3 == _p1 && ! TREE_SIDE_EFFECTS (_p3)) || (operand_equal_p (_p3, _p1, 0) && types_match (_p3, _p1)))
			{
			  {
			    tree captures[5] ATTRIBUTE_UNUSED = { _p0, _p1, _q40, _q41, _q42 };
			    if (ANY_INTEGRAL_TYPE_P (type)
 || (FLOAT_TYPE_P (type)
 && fold_real_zero_addition_p (type, NULL_TREE, captures[4], 0))
)
			      {
				gimple_seq *lseq = seq;
				if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2844;
				{
				  res_op->set_op (CFN_COND_ADD, type, 4);
				  {
				    tree _o1[2], _r1;
				    _o1[0] = captures[0];
				    _o1[1] = captures[2];
				    gimple_match_op tem_op (res_op->cond.any_else (), BIT_AND_EXPR, TREE_TYPE (_o1[0]), _o1[0], _o1[1]);
				    tem_op.resimplify (lseq, valueize);
				    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
				    if (!_r1) goto next_after_fail2844;
				    res_op->ops[0] = _r1;
				  }
				  res_op->ops[1] = captures[1];
				  res_op->ops[2] = captures[3];
				  res_op->ops[3] = captures[1];
				  res_op->resimplify (lseq, valueize);
				  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1269, __FILE__, __LINE__, true);
				  return true;
				}
next_after_fail2844:;
			      }
			  }
		        }
		    }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  return false;
}

bool
gimple_simplify (gimple_match_op *res_op, gimple_seq *seq,
                 tree (*valueize)(tree) ATTRIBUTE_UNUSED,
                 code_helper code, const tree type, tree _p0, tree _p1, tree _p2, tree _p3)
{
  switch (code.get_rep())
    {
    case -CFN_COND_MUL:
      return gimple_simplify_CFN_COND_MUL (res_op, seq, valueize, code, type, _p0, _p1, _p2, _p3);
    case -CFN_COND_ADD:
      return gimple_simplify_CFN_COND_ADD (res_op, seq, valueize, code, type, _p0, _p1, _p2, _p3);
    default:;
    }
  return false;
}

bool
gimple_simplify_CFN_VCOND_MASK_LEN (gimple_match_op *res_op, gimple_seq *seq,
                 tree (*valueize)(tree) ATTRIBUTE_UNUSED,
                 code_helper ARG_UNUSED (code), tree ARG_UNUSED (type), tree _p0, tree _p1, tree _p2, tree _p3, tree _p4)
{
  const bool debug_dump = dump_file && (dump_flags & TDF_FOLDING);
  switch (TREE_CODE (_p1))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p1))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case VIEW_CONVERT_EXPR:
	        {
		  tree _q30 = TREE_OPERAND (gimple_assign_rhs1 (_a1), 0);
		  if ((TREE_CODE (_q30) == SSA_NAME
		       || is_gimple_min_invariant (_q30)))
		    {
		      _q30 = do_valueize (valueize, _q30);
		      switch (TREE_CODE (_q30))
		        {
			case SSA_NAME:
			  if (gimple *_d2 = get_def (valueize, _q30))
			    {
			      if (gassign *_a2 = dyn_cast <gassign *> (_d2))
			        switch (gimple_assign_rhs_code (_a2))
				  {
				  case NEGATE_EXPR:
				    {
				      tree _q40 = gimple_assign_rhs1 (_a2);
				      _q40 = do_valueize (valueize, _q40);
				      {
					tree captures[6] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _p2, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[1]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_NEG), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2845;
						{
						  res_op->set_op (CFN_COND_LEN_NEG, type, 5);
						  res_op->ops[0] = captures[0];
						  {
						    tree _o1[1], _r1;
						    _o1[0] = captures[2];
						    gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, type, _o1[0]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2845;
						    res_op->ops[1] = _r1;
						  }
						  res_op->ops[2] = captures[3];
						  res_op->ops[3] = captures[4];
						  res_op->ops[4] = captures[5];
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1270, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2845:;
					      }
					}
				      }
				      break;
				    }
				  case BIT_NOT_EXPR:
				    {
				      tree _q40 = gimple_assign_rhs1 (_a2);
				      _q40 = do_valueize (valueize, _q40);
				      {
					tree captures[6] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _p2, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[1]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_NOT), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2846;
						{
						  res_op->set_op (CFN_COND_LEN_NOT, type, 5);
						  res_op->ops[0] = captures[0];
						  {
						    tree _o1[1], _r1;
						    _o1[0] = captures[2];
						    gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, type, _o1[0]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2846;
						    res_op->ops[1] = _r1;
						  }
						  res_op->ops[2] = captures[3];
						  res_op->ops[3] = captures[4];
						  res_op->ops[4] = captures[5];
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1270, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2846:;
					      }
					}
				      }
				      break;
				    }
				  default:;
				  }
			    }
			  break;
		        default:;
		        }
		    }
	          break;
	        }
	      case NEGATE_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  {
		    tree captures[6] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _p2, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[1]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_NEG), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2847;
			    {
			      res_op->set_op (CFN_COND_LEN_NEG, type, 5);
			      res_op->ops[0] = captures[0];
			      {
				tree _o1[1], _r1;
				_o1[0] = captures[2];
				gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, type, _o1[0]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2847;
				res_op->ops[1] = _r1;
			      }
			      res_op->ops[2] = captures[3];
			      res_op->ops[3] = captures[4];
			      res_op->ops[4] = captures[5];
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1270, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2847:;
			  }
		    }
		  }
	          break;
	        }
	      case BIT_NOT_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  {
		    tree captures[6] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _p2, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[1]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_NOT), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2848;
			    {
			      res_op->set_op (CFN_COND_LEN_NOT, type, 5);
			      res_op->ops[0] = captures[0];
			      {
				tree _o1[1], _r1;
				_o1[0] = captures[2];
				gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, type, _o1[0]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2848;
				res_op->ops[1] = _r1;
			      }
			      res_op->ops[2] = captures[3];
			      res_op->ops[3] = captures[4];
			      res_op->ops[4] = captures[5];
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1270, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2848:;
			  }
		    }
		  }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  switch (TREE_CODE (_p2))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p2))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case VIEW_CONVERT_EXPR:
	        {
		  tree _q40 = TREE_OPERAND (gimple_assign_rhs1 (_a1), 0);
		  if ((TREE_CODE (_q40) == SSA_NAME
		       || is_gimple_min_invariant (_q40)))
		    {
		      _q40 = do_valueize (valueize, _q40);
		      switch (TREE_CODE (_q40))
		        {
			case SSA_NAME:
			  if (gimple *_d2 = get_def (valueize, _q40))
			    {
			      if (gassign *_a2 = dyn_cast <gassign *> (_d2))
			        switch (gimple_assign_rhs_code (_a2))
				  {
				  case NEGATE_EXPR:
				    {
				      tree _q50 = gimple_assign_rhs1 (_a2);
				      _q50 = do_valueize (valueize, _q50);
				      {
					tree captures[6] ATTRIBUTE_UNUSED = { _p0, _p1, _q40, _q50, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[2]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_NEG), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2849;
						{
						  res_op->set_op (CFN_COND_LEN_NEG, type, 5);
						  {
						    tree _o1[1], _r1;
						    _o1[0] = captures[0];
						    gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o1[0]), _o1[0]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2849;
						    res_op->ops[0] = _r1;
						  }
						  {
						    tree _o1[1], _r1;
						    _o1[0] = captures[3];
						    gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, type, _o1[0]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2849;
						    res_op->ops[1] = _r1;
						  }
						  res_op->ops[2] = captures[1];
						  res_op->ops[3] = captures[4];
						  res_op->ops[4] = captures[5];
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1271, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2849:;
					      }
					}
				      }
				      break;
				    }
				  case BIT_NOT_EXPR:
				    {
				      tree _q50 = gimple_assign_rhs1 (_a2);
				      _q50 = do_valueize (valueize, _q50);
				      {
					tree captures[6] ATTRIBUTE_UNUSED = { _p0, _p1, _q40, _q50, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[2]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_NOT), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2850;
						{
						  res_op->set_op (CFN_COND_LEN_NOT, type, 5);
						  {
						    tree _o1[1], _r1;
						    _o1[0] = captures[0];
						    gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o1[0]), _o1[0]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2850;
						    res_op->ops[0] = _r1;
						  }
						  {
						    tree _o1[1], _r1;
						    _o1[0] = captures[3];
						    gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, type, _o1[0]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2850;
						    res_op->ops[1] = _r1;
						  }
						  res_op->ops[2] = captures[1];
						  res_op->ops[3] = captures[4];
						  res_op->ops[4] = captures[5];
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1271, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2850:;
					      }
					}
				      }
				      break;
				    }
				  default:;
				  }
			    }
			  break;
		        default:;
		        }
		    }
	          break;
	        }
	      case NEGATE_EXPR:
	        {
		  tree _q40 = gimple_assign_rhs1 (_a1);
		  _q40 = do_valueize (valueize, _q40);
		  {
		    tree captures[6] ATTRIBUTE_UNUSED = { _p0, _p1, _p2, _q40, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[2]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_NEG), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2851;
			    {
			      res_op->set_op (CFN_COND_LEN_NEG, type, 5);
			      {
				tree _o1[1], _r1;
				_o1[0] = captures[0];
				gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o1[0]), _o1[0]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2851;
				res_op->ops[0] = _r1;
			      }
			      {
				tree _o1[1], _r1;
				_o1[0] = captures[3];
				gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, type, _o1[0]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2851;
				res_op->ops[1] = _r1;
			      }
			      res_op->ops[2] = captures[1];
			      res_op->ops[3] = captures[4];
			      res_op->ops[4] = captures[5];
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1271, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2851:;
			  }
		    }
		  }
	          break;
	        }
	      case BIT_NOT_EXPR:
	        {
		  tree _q40 = gimple_assign_rhs1 (_a1);
		  _q40 = do_valueize (valueize, _q40);
		  {
		    tree captures[6] ATTRIBUTE_UNUSED = { _p0, _p1, _p2, _q40, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[2]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_NOT), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2852;
			    {
			      res_op->set_op (CFN_COND_LEN_NOT, type, 5);
			      {
				tree _o1[1], _r1;
				_o1[0] = captures[0];
				gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o1[0]), _o1[0]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2852;
				res_op->ops[0] = _r1;
			      }
			      {
				tree _o1[1], _r1;
				_o1[0] = captures[3];
				gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, type, _o1[0]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2852;
				res_op->ops[1] = _r1;
			      }
			      res_op->ops[2] = captures[1];
			      res_op->ops[3] = captures[4];
			      res_op->ops[4] = captures[5];
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1271, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2852:;
			  }
		    }
		  }
	          break;
	        }
	      default:;
	      }
        }
      break;
    default:;
    }
  switch (TREE_CODE (_p1))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p1))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case VIEW_CONVERT_EXPR:
	        {
		  tree _q30 = TREE_OPERAND (gimple_assign_rhs1 (_a1), 0);
		  if ((TREE_CODE (_q30) == SSA_NAME
		       || is_gimple_min_invariant (_q30)))
		    {
		      _q30 = do_valueize (valueize, _q30);
		      switch (TREE_CODE (_q30))
		        {
			case SSA_NAME:
			  if (gimple *_d2 = get_def (valueize, _q30))
			    {
			      if (gassign *_a2 = dyn_cast <gassign *> (_d2))
			        switch (gimple_assign_rhs_code (_a2))
				  {
				  case PLUS_EXPR:
				    {
				      tree _q40 = gimple_assign_rhs1 (_a2);
				      _q40 = do_valueize (valueize, _q40);
				      tree _q41 = gimple_assign_rhs2 (_a2);
				      _q41 = do_valueize (valueize, _q41);
				      if (tree_swap_operands_p (_q40, _q41))
				        std::swap (_q40, _q41);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _q41, _p2, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[1]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_ADD), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2853;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    _o1[0] = captures[0];
						    _o1[1] = captures[2];
						    _o1[2] = captures[3];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[4];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2853;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_ADD, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2853;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2853:;
					      }
					}
				      }
				      break;
				    }
				  case MINUS_EXPR:
				    {
				      tree _q40 = gimple_assign_rhs1 (_a2);
				      _q40 = do_valueize (valueize, _q40);
				      tree _q41 = gimple_assign_rhs2 (_a2);
				      _q41 = do_valueize (valueize, _q41);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _q41, _p2, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[1]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_SUB), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2854;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    _o1[0] = captures[0];
						    _o1[1] = captures[2];
						    _o1[2] = captures[3];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[4];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2854;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_SUB, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2854;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2854:;
					      }
					}
				      }
				      break;
				    }
				  case MULT_EXPR:
				    {
				      tree _q40 = gimple_assign_rhs1 (_a2);
				      _q40 = do_valueize (valueize, _q40);
				      tree _q41 = gimple_assign_rhs2 (_a2);
				      _q41 = do_valueize (valueize, _q41);
				      if (tree_swap_operands_p (_q40, _q41))
				        std::swap (_q40, _q41);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _q41, _p2, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[1]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_MUL), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2855;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    _o1[0] = captures[0];
						    _o1[1] = captures[2];
						    _o1[2] = captures[3];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[4];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2855;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_MUL, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2855;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2855:;
					      }
					}
				      }
				      break;
				    }
				  case TRUNC_DIV_EXPR:
				    {
				      tree _q40 = gimple_assign_rhs1 (_a2);
				      _q40 = do_valueize (valueize, _q40);
				      tree _q41 = gimple_assign_rhs2 (_a2);
				      _q41 = do_valueize (valueize, _q41);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _q41, _p2, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[1]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_DIV), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2856;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    _o1[0] = captures[0];
						    _o1[1] = captures[2];
						    _o1[2] = captures[3];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[4];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2856;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_DIV, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2856;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2856:;
					      }
					}
				      }
				      break;
				    }
				  case TRUNC_MOD_EXPR:
				    {
				      tree _q40 = gimple_assign_rhs1 (_a2);
				      _q40 = do_valueize (valueize, _q40);
				      tree _q41 = gimple_assign_rhs2 (_a2);
				      _q41 = do_valueize (valueize, _q41);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _q41, _p2, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[1]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_MOD), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2857;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    _o1[0] = captures[0];
						    _o1[1] = captures[2];
						    _o1[2] = captures[3];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[4];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2857;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_MOD, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2857;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2857:;
					      }
					}
				      }
				      break;
				    }
				  case RDIV_EXPR:
				    {
				      tree _q40 = gimple_assign_rhs1 (_a2);
				      _q40 = do_valueize (valueize, _q40);
				      tree _q41 = gimple_assign_rhs2 (_a2);
				      _q41 = do_valueize (valueize, _q41);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _q41, _p2, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[1]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_RDIV), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2858;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    _o1[0] = captures[0];
						    _o1[1] = captures[2];
						    _o1[2] = captures[3];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[4];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2858;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_RDIV, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2858;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2858:;
					      }
					}
				      }
				      break;
				    }
				  case MIN_EXPR:
				    {
				      tree _q40 = gimple_assign_rhs1 (_a2);
				      _q40 = do_valueize (valueize, _q40);
				      tree _q41 = gimple_assign_rhs2 (_a2);
				      _q41 = do_valueize (valueize, _q41);
				      if (tree_swap_operands_p (_q40, _q41))
				        std::swap (_q40, _q41);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _q41, _p2, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[1]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_MIN), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2859;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    _o1[0] = captures[0];
						    _o1[1] = captures[2];
						    _o1[2] = captures[3];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[4];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2859;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_MIN, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2859;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2859:;
					      }
					}
				      }
				      break;
				    }
				  case MAX_EXPR:
				    {
				      tree _q40 = gimple_assign_rhs1 (_a2);
				      _q40 = do_valueize (valueize, _q40);
				      tree _q41 = gimple_assign_rhs2 (_a2);
				      _q41 = do_valueize (valueize, _q41);
				      if (tree_swap_operands_p (_q40, _q41))
				        std::swap (_q40, _q41);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _q41, _p2, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[1]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_MAX), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2860;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    _o1[0] = captures[0];
						    _o1[1] = captures[2];
						    _o1[2] = captures[3];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[4];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2860;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_MAX, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2860;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2860:;
					      }
					}
				      }
				      break;
				    }
				  case BIT_AND_EXPR:
				    {
				      tree _q40 = gimple_assign_rhs1 (_a2);
				      _q40 = do_valueize (valueize, _q40);
				      tree _q41 = gimple_assign_rhs2 (_a2);
				      _q41 = do_valueize (valueize, _q41);
				      if (tree_swap_operands_p (_q40, _q41))
				        std::swap (_q40, _q41);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _q41, _p2, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[1]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_AND), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2861;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    _o1[0] = captures[0];
						    _o1[1] = captures[2];
						    _o1[2] = captures[3];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[4];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2861;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_AND, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2861;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2861:;
					      }
					}
				      }
				      break;
				    }
				  case BIT_IOR_EXPR:
				    {
				      tree _q40 = gimple_assign_rhs1 (_a2);
				      _q40 = do_valueize (valueize, _q40);
				      tree _q41 = gimple_assign_rhs2 (_a2);
				      _q41 = do_valueize (valueize, _q41);
				      if (tree_swap_operands_p (_q40, _q41))
				        std::swap (_q40, _q41);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _q41, _p2, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[1]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_IOR), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2862;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    _o1[0] = captures[0];
						    _o1[1] = captures[2];
						    _o1[2] = captures[3];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[4];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2862;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_IOR, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2862;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2862:;
					      }
					}
				      }
				      break;
				    }
				  case BIT_XOR_EXPR:
				    {
				      tree _q40 = gimple_assign_rhs1 (_a2);
				      _q40 = do_valueize (valueize, _q40);
				      tree _q41 = gimple_assign_rhs2 (_a2);
				      _q41 = do_valueize (valueize, _q41);
				      if (tree_swap_operands_p (_q40, _q41))
				        std::swap (_q40, _q41);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _q41, _p2, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[1]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_XOR), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2863;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    _o1[0] = captures[0];
						    _o1[1] = captures[2];
						    _o1[2] = captures[3];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[4];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2863;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_XOR, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2863;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2863:;
					      }
					}
				      }
				      break;
				    }
				  case LSHIFT_EXPR:
				    {
				      tree _q40 = gimple_assign_rhs1 (_a2);
				      _q40 = do_valueize (valueize, _q40);
				      tree _q41 = gimple_assign_rhs2 (_a2);
				      _q41 = do_valueize (valueize, _q41);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _q41, _p2, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[1]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_SHL), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2864;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    _o1[0] = captures[0];
						    _o1[1] = captures[2];
						    _o1[2] = captures[3];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[4];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2864;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_SHL, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2864;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2864:;
					      }
					}
				      }
				      break;
				    }
				  case RSHIFT_EXPR:
				    {
				      tree _q40 = gimple_assign_rhs1 (_a2);
				      _q40 = do_valueize (valueize, _q40);
				      tree _q41 = gimple_assign_rhs2 (_a2);
				      _q41 = do_valueize (valueize, _q41);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _q41, _p2, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[1]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_SHR), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2865;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    _o1[0] = captures[0];
						    _o1[1] = captures[2];
						    _o1[2] = captures[3];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[4];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2865;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_SHR, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2865;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2865:;
					      }
					}
				      }
				      break;
				    }
				  default:;
				  }
			      else if (gcall *_c2 = dyn_cast <gcall *> (_d2))
			        switch (gimple_call_combined_fn (_c2))
				  {
				  case CFN_FMAX:
				    if (gimple_call_num_args (_c2) == 2)
				      {
					tree _q40 = gimple_call_arg (_c2, 0);
					_q40 = do_valueize (valueize, _q40);
					tree _q41 = gimple_call_arg (_c2, 1);
					_q41 = do_valueize (valueize, _q41);
					{
					  tree captures[7] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _q41, _p2, _p3, _p4 };
					  {
 tree op_type = TREE_TYPE (captures[1]);
					      if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_FMAX), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
						{
						  gimple_seq *lseq = seq;
						  if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2866;
						  {
						    res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						    {
						      tree _o1[6], _r1;
						      _o1[0] = captures[0];
						      _o1[1] = captures[2];
						      _o1[2] = captures[3];
						      {
							tree _o2[1], _r2;
							_o2[0] = captures[4];
							gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
							tem_op.resimplify (lseq, valueize);
							_r2 = maybe_push_res_to_seq (&tem_op, lseq);
							if (!_r2) goto next_after_fail2866;
							_o1[3] = _r2;
						      }
						      _o1[4] = captures[5];
						      _o1[5] = captures[6];
						      gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_FMAX, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						      tem_op.resimplify (lseq, valueize);
						      _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r1) goto next_after_fail2866;
						      res_op->ops[0] = _r1;
						    }
						    res_op->resimplify (lseq, valueize);
						    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
						    return true;
						  }
next_after_fail2866:;
						}
					  }
					}
				      }
				    break;
				  case CFN_FMIN:
				    if (gimple_call_num_args (_c2) == 2)
				      {
					tree _q40 = gimple_call_arg (_c2, 0);
					_q40 = do_valueize (valueize, _q40);
					tree _q41 = gimple_call_arg (_c2, 1);
					_q41 = do_valueize (valueize, _q41);
					{
					  tree captures[7] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _q41, _p2, _p3, _p4 };
					  {
 tree op_type = TREE_TYPE (captures[1]);
					      if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_FMIN), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
						{
						  gimple_seq *lseq = seq;
						  if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2867;
						  {
						    res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						    {
						      tree _o1[6], _r1;
						      _o1[0] = captures[0];
						      _o1[1] = captures[2];
						      _o1[2] = captures[3];
						      {
							tree _o2[1], _r2;
							_o2[0] = captures[4];
							gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
							tem_op.resimplify (lseq, valueize);
							_r2 = maybe_push_res_to_seq (&tem_op, lseq);
							if (!_r2) goto next_after_fail2867;
							_o1[3] = _r2;
						      }
						      _o1[4] = captures[5];
						      _o1[5] = captures[6];
						      gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_FMIN, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						      tem_op.resimplify (lseq, valueize);
						      _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r1) goto next_after_fail2867;
						      res_op->ops[0] = _r1;
						    }
						    res_op->resimplify (lseq, valueize);
						    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
						    return true;
						  }
next_after_fail2867:;
						}
					  }
					}
				      }
				    break;
				  case CFN_COPYSIGN:
				    if (gimple_call_num_args (_c2) == 2)
				      {
					tree _q40 = gimple_call_arg (_c2, 0);
					_q40 = do_valueize (valueize, _q40);
					tree _q41 = gimple_call_arg (_c2, 1);
					_q41 = do_valueize (valueize, _q41);
					{
					  tree captures[7] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _q41, _p2, _p3, _p4 };
					  {
 tree op_type = TREE_TYPE (captures[1]);
					      if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_COPYSIGN), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
						{
						  gimple_seq *lseq = seq;
						  if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2868;
						  {
						    res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						    {
						      tree _o1[6], _r1;
						      _o1[0] = captures[0];
						      _o1[1] = captures[2];
						      _o1[2] = captures[3];
						      {
							tree _o2[1], _r2;
							_o2[0] = captures[4];
							gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
							tem_op.resimplify (lseq, valueize);
							_r2 = maybe_push_res_to_seq (&tem_op, lseq);
							if (!_r2) goto next_after_fail2868;
							_o1[3] = _r2;
						      }
						      _o1[4] = captures[5];
						      _o1[5] = captures[6];
						      gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_COPYSIGN, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						      tem_op.resimplify (lseq, valueize);
						      _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r1) goto next_after_fail2868;
						      res_op->ops[0] = _r1;
						    }
						    res_op->resimplify (lseq, valueize);
						    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
						    return true;
						  }
next_after_fail2868:;
						}
					  }
					}
				      }
				    break;
				  default:;
				  }
			    }
			  break;
		        default:;
		        }
		    }
	          break;
	        }
	      case PLUS_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  if (tree_swap_operands_p (_q30, _q31))
		    std::swap (_q30, _q31);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _p2, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[1]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_ADD), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2869;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				_o1[0] = captures[0];
				_o1[1] = captures[2];
				_o1[2] = captures[3];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[4];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2869;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_ADD, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2869;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2869:;
			  }
		    }
		  }
	          break;
	        }
	      case MINUS_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _p2, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[1]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_SUB), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2870;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				_o1[0] = captures[0];
				_o1[1] = captures[2];
				_o1[2] = captures[3];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[4];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2870;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_SUB, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2870;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2870:;
			  }
		    }
		  }
	          break;
	        }
	      case MULT_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  if (tree_swap_operands_p (_q30, _q31))
		    std::swap (_q30, _q31);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _p2, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[1]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_MUL), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2871;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				_o1[0] = captures[0];
				_o1[1] = captures[2];
				_o1[2] = captures[3];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[4];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2871;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_MUL, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2871;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2871:;
			  }
		    }
		  }
	          break;
	        }
	      case TRUNC_DIV_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _p2, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[1]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_DIV), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2872;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				_o1[0] = captures[0];
				_o1[1] = captures[2];
				_o1[2] = captures[3];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[4];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2872;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_DIV, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2872;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2872:;
			  }
		    }
		  }
	          break;
	        }
	      case TRUNC_MOD_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _p2, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[1]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_MOD), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2873;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				_o1[0] = captures[0];
				_o1[1] = captures[2];
				_o1[2] = captures[3];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[4];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2873;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_MOD, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2873;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2873:;
			  }
		    }
		  }
	          break;
	        }
	      case RDIV_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _p2, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[1]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_RDIV), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2874;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				_o1[0] = captures[0];
				_o1[1] = captures[2];
				_o1[2] = captures[3];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[4];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2874;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_RDIV, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2874;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2874:;
			  }
		    }
		  }
	          break;
	        }
	      case MIN_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  if (tree_swap_operands_p (_q30, _q31))
		    std::swap (_q30, _q31);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _p2, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[1]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_MIN), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2875;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				_o1[0] = captures[0];
				_o1[1] = captures[2];
				_o1[2] = captures[3];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[4];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2875;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_MIN, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2875;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2875:;
			  }
		    }
		  }
	          break;
	        }
	      case MAX_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  if (tree_swap_operands_p (_q30, _q31))
		    std::swap (_q30, _q31);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _p2, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[1]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_MAX), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2876;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				_o1[0] = captures[0];
				_o1[1] = captures[2];
				_o1[2] = captures[3];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[4];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2876;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_MAX, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2876;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2876:;
			  }
		    }
		  }
	          break;
	        }
	      case BIT_AND_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  if (tree_swap_operands_p (_q30, _q31))
		    std::swap (_q30, _q31);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _p2, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[1]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_AND), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2877;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				_o1[0] = captures[0];
				_o1[1] = captures[2];
				_o1[2] = captures[3];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[4];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2877;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_AND, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2877;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2877:;
			  }
		    }
		  }
	          break;
	        }
	      case BIT_IOR_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  if (tree_swap_operands_p (_q30, _q31))
		    std::swap (_q30, _q31);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _p2, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[1]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_IOR), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2878;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				_o1[0] = captures[0];
				_o1[1] = captures[2];
				_o1[2] = captures[3];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[4];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2878;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_IOR, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2878;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2878:;
			  }
		    }
		  }
	          break;
	        }
	      case BIT_XOR_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  if (tree_swap_operands_p (_q30, _q31))
		    std::swap (_q30, _q31);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _p2, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[1]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_XOR), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2879;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				_o1[0] = captures[0];
				_o1[1] = captures[2];
				_o1[2] = captures[3];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[4];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2879;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_XOR, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2879;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2879:;
			  }
		    }
		  }
	          break;
	        }
	      case LSHIFT_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _p2, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[1]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_SHL), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2880;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				_o1[0] = captures[0];
				_o1[1] = captures[2];
				_o1[2] = captures[3];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[4];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2880;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_SHL, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2880;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2880:;
			  }
		    }
		  }
	          break;
	        }
	      case RSHIFT_EXPR:
	        {
		  tree _q30 = gimple_assign_rhs1 (_a1);
		  _q30 = do_valueize (valueize, _q30);
		  tree _q31 = gimple_assign_rhs2 (_a1);
		  _q31 = do_valueize (valueize, _q31);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _p2, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[1]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_SHR), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2881;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				_o1[0] = captures[0];
				_o1[1] = captures[2];
				_o1[2] = captures[3];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[4];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2881;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_SHR, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2881;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2881:;
			  }
		    }
		  }
	          break;
	        }
	      default:;
	      }
	  else if (gcall *_c1 = dyn_cast <gcall *> (_d1))
	    switch (gimple_call_combined_fn (_c1))
	      {
	      case CFN_FMAX:
	        if (gimple_call_num_args (_c1) == 2)
	          {
		    tree _q30 = gimple_call_arg (_c1, 0);
		    _q30 = do_valueize (valueize, _q30);
		    tree _q31 = gimple_call_arg (_c1, 1);
		    _q31 = do_valueize (valueize, _q31);
		    {
		      tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _p2, _p3, _p4 };
		      {
 tree op_type = TREE_TYPE (captures[1]);
			  if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_FMAX), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
			    {
			      gimple_seq *lseq = seq;
			      if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2882;
			      {
				res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
				{
				  tree _o1[6], _r1;
				  _o1[0] = captures[0];
				  _o1[1] = captures[2];
				  _o1[2] = captures[3];
				  {
				    tree _o2[1], _r2;
				    _o2[0] = captures[4];
				    gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				    tem_op.resimplify (lseq, valueize);
				    _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				    if (!_r2) goto next_after_fail2882;
				    _o1[3] = _r2;
				  }
				  _o1[4] = captures[5];
				  _o1[5] = captures[6];
				  gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_FMAX, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				  tem_op.resimplify (lseq, valueize);
				  _r1 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r1) goto next_after_fail2882;
				  res_op->ops[0] = _r1;
				}
				res_op->resimplify (lseq, valueize);
				if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
				return true;
			      }
next_after_fail2882:;
			    }
		      }
		    }
	          }
	        break;
	      case CFN_FMIN:
	        if (gimple_call_num_args (_c1) == 2)
	          {
		    tree _q30 = gimple_call_arg (_c1, 0);
		    _q30 = do_valueize (valueize, _q30);
		    tree _q31 = gimple_call_arg (_c1, 1);
		    _q31 = do_valueize (valueize, _q31);
		    {
		      tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _p2, _p3, _p4 };
		      {
 tree op_type = TREE_TYPE (captures[1]);
			  if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_FMIN), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
			    {
			      gimple_seq *lseq = seq;
			      if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2883;
			      {
				res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
				{
				  tree _o1[6], _r1;
				  _o1[0] = captures[0];
				  _o1[1] = captures[2];
				  _o1[2] = captures[3];
				  {
				    tree _o2[1], _r2;
				    _o2[0] = captures[4];
				    gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				    tem_op.resimplify (lseq, valueize);
				    _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				    if (!_r2) goto next_after_fail2883;
				    _o1[3] = _r2;
				  }
				  _o1[4] = captures[5];
				  _o1[5] = captures[6];
				  gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_FMIN, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				  tem_op.resimplify (lseq, valueize);
				  _r1 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r1) goto next_after_fail2883;
				  res_op->ops[0] = _r1;
				}
				res_op->resimplify (lseq, valueize);
				if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
				return true;
			      }
next_after_fail2883:;
			    }
		      }
		    }
	          }
	        break;
	      case CFN_COPYSIGN:
	        if (gimple_call_num_args (_c1) == 2)
	          {
		    tree _q30 = gimple_call_arg (_c1, 0);
		    _q30 = do_valueize (valueize, _q30);
		    tree _q31 = gimple_call_arg (_c1, 1);
		    _q31 = do_valueize (valueize, _q31);
		    {
		      tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _p2, _p3, _p4 };
		      {
 tree op_type = TREE_TYPE (captures[1]);
			  if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_COPYSIGN), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[1])
)
			    {
			      gimple_seq *lseq = seq;
			      if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2884;
			      {
				res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
				{
				  tree _o1[6], _r1;
				  _o1[0] = captures[0];
				  _o1[1] = captures[2];
				  _o1[2] = captures[3];
				  {
				    tree _o2[1], _r2;
				    _o2[0] = captures[4];
				    gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				    tem_op.resimplify (lseq, valueize);
				    _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				    if (!_r2) goto next_after_fail2884;
				    _o1[3] = _r2;
				  }
				  _o1[4] = captures[5];
				  _o1[5] = captures[6];
				  gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_COPYSIGN, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				  tem_op.resimplify (lseq, valueize);
				  _r1 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r1) goto next_after_fail2884;
				  res_op->ops[0] = _r1;
				}
				res_op->resimplify (lseq, valueize);
				if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1272, __FILE__, __LINE__, true);
				return true;
			      }
next_after_fail2884:;
			    }
		      }
		    }
	          }
	        break;
	      default:;
	      }
        }
      break;
    default:;
    }
  switch (TREE_CODE (_p2))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p2))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case VIEW_CONVERT_EXPR:
	        {
		  tree _q40 = TREE_OPERAND (gimple_assign_rhs1 (_a1), 0);
		  if ((TREE_CODE (_q40) == SSA_NAME
		       || is_gimple_min_invariant (_q40)))
		    {
		      _q40 = do_valueize (valueize, _q40);
		      switch (TREE_CODE (_q40))
		        {
			case SSA_NAME:
			  if (gimple *_d2 = get_def (valueize, _q40))
			    {
			      if (gassign *_a2 = dyn_cast <gassign *> (_d2))
			        switch (gimple_assign_rhs_code (_a2))
				  {
				  case PLUS_EXPR:
				    {
				      tree _q50 = gimple_assign_rhs1 (_a2);
				      _q50 = do_valueize (valueize, _q50);
				      tree _q51 = gimple_assign_rhs2 (_a2);
				      _q51 = do_valueize (valueize, _q51);
				      if (tree_swap_operands_p (_q50, _q51))
				        std::swap (_q50, _q51);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q40, _q50, _q51, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[2]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_ADD), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2885;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[0];
						      gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2885;
						      _o1[0] = _r2;
						    }
						    _o1[1] = captures[3];
						    _o1[2] = captures[4];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[1];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2885;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_ADD, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2885;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2885:;
					      }
					}
				      }
				      break;
				    }
				  case MINUS_EXPR:
				    {
				      tree _q50 = gimple_assign_rhs1 (_a2);
				      _q50 = do_valueize (valueize, _q50);
				      tree _q51 = gimple_assign_rhs2 (_a2);
				      _q51 = do_valueize (valueize, _q51);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q40, _q50, _q51, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[2]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_SUB), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2886;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[0];
						      gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2886;
						      _o1[0] = _r2;
						    }
						    _o1[1] = captures[3];
						    _o1[2] = captures[4];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[1];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2886;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_SUB, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2886;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2886:;
					      }
					}
				      }
				      break;
				    }
				  case MULT_EXPR:
				    {
				      tree _q50 = gimple_assign_rhs1 (_a2);
				      _q50 = do_valueize (valueize, _q50);
				      tree _q51 = gimple_assign_rhs2 (_a2);
				      _q51 = do_valueize (valueize, _q51);
				      if (tree_swap_operands_p (_q50, _q51))
				        std::swap (_q50, _q51);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q40, _q50, _q51, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[2]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_MUL), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2887;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[0];
						      gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2887;
						      _o1[0] = _r2;
						    }
						    _o1[1] = captures[3];
						    _o1[2] = captures[4];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[1];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2887;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_MUL, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2887;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2887:;
					      }
					}
				      }
				      break;
				    }
				  case TRUNC_DIV_EXPR:
				    {
				      tree _q50 = gimple_assign_rhs1 (_a2);
				      _q50 = do_valueize (valueize, _q50);
				      tree _q51 = gimple_assign_rhs2 (_a2);
				      _q51 = do_valueize (valueize, _q51);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q40, _q50, _q51, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[2]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_DIV), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2888;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[0];
						      gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2888;
						      _o1[0] = _r2;
						    }
						    _o1[1] = captures[3];
						    _o1[2] = captures[4];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[1];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2888;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_DIV, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2888;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2888:;
					      }
					}
				      }
				      break;
				    }
				  case TRUNC_MOD_EXPR:
				    {
				      tree _q50 = gimple_assign_rhs1 (_a2);
				      _q50 = do_valueize (valueize, _q50);
				      tree _q51 = gimple_assign_rhs2 (_a2);
				      _q51 = do_valueize (valueize, _q51);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q40, _q50, _q51, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[2]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_MOD), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2889;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[0];
						      gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2889;
						      _o1[0] = _r2;
						    }
						    _o1[1] = captures[3];
						    _o1[2] = captures[4];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[1];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2889;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_MOD, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2889;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2889:;
					      }
					}
				      }
				      break;
				    }
				  case RDIV_EXPR:
				    {
				      tree _q50 = gimple_assign_rhs1 (_a2);
				      _q50 = do_valueize (valueize, _q50);
				      tree _q51 = gimple_assign_rhs2 (_a2);
				      _q51 = do_valueize (valueize, _q51);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q40, _q50, _q51, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[2]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_RDIV), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2890;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[0];
						      gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2890;
						      _o1[0] = _r2;
						    }
						    _o1[1] = captures[3];
						    _o1[2] = captures[4];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[1];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2890;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_RDIV, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2890;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2890:;
					      }
					}
				      }
				      break;
				    }
				  case MIN_EXPR:
				    {
				      tree _q50 = gimple_assign_rhs1 (_a2);
				      _q50 = do_valueize (valueize, _q50);
				      tree _q51 = gimple_assign_rhs2 (_a2);
				      _q51 = do_valueize (valueize, _q51);
				      if (tree_swap_operands_p (_q50, _q51))
				        std::swap (_q50, _q51);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q40, _q50, _q51, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[2]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_MIN), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2891;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[0];
						      gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2891;
						      _o1[0] = _r2;
						    }
						    _o1[1] = captures[3];
						    _o1[2] = captures[4];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[1];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2891;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_MIN, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2891;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2891:;
					      }
					}
				      }
				      break;
				    }
				  case MAX_EXPR:
				    {
				      tree _q50 = gimple_assign_rhs1 (_a2);
				      _q50 = do_valueize (valueize, _q50);
				      tree _q51 = gimple_assign_rhs2 (_a2);
				      _q51 = do_valueize (valueize, _q51);
				      if (tree_swap_operands_p (_q50, _q51))
				        std::swap (_q50, _q51);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q40, _q50, _q51, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[2]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_MAX), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2892;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[0];
						      gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2892;
						      _o1[0] = _r2;
						    }
						    _o1[1] = captures[3];
						    _o1[2] = captures[4];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[1];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2892;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_MAX, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2892;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2892:;
					      }
					}
				      }
				      break;
				    }
				  case BIT_AND_EXPR:
				    {
				      tree _q50 = gimple_assign_rhs1 (_a2);
				      _q50 = do_valueize (valueize, _q50);
				      tree _q51 = gimple_assign_rhs2 (_a2);
				      _q51 = do_valueize (valueize, _q51);
				      if (tree_swap_operands_p (_q50, _q51))
				        std::swap (_q50, _q51);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q40, _q50, _q51, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[2]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_AND), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2893;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[0];
						      gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2893;
						      _o1[0] = _r2;
						    }
						    _o1[1] = captures[3];
						    _o1[2] = captures[4];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[1];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2893;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_AND, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2893;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2893:;
					      }
					}
				      }
				      break;
				    }
				  case BIT_IOR_EXPR:
				    {
				      tree _q50 = gimple_assign_rhs1 (_a2);
				      _q50 = do_valueize (valueize, _q50);
				      tree _q51 = gimple_assign_rhs2 (_a2);
				      _q51 = do_valueize (valueize, _q51);
				      if (tree_swap_operands_p (_q50, _q51))
				        std::swap (_q50, _q51);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q40, _q50, _q51, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[2]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_IOR), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2894;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[0];
						      gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2894;
						      _o1[0] = _r2;
						    }
						    _o1[1] = captures[3];
						    _o1[2] = captures[4];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[1];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2894;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_IOR, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2894;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2894:;
					      }
					}
				      }
				      break;
				    }
				  case BIT_XOR_EXPR:
				    {
				      tree _q50 = gimple_assign_rhs1 (_a2);
				      _q50 = do_valueize (valueize, _q50);
				      tree _q51 = gimple_assign_rhs2 (_a2);
				      _q51 = do_valueize (valueize, _q51);
				      if (tree_swap_operands_p (_q50, _q51))
				        std::swap (_q50, _q51);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q40, _q50, _q51, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[2]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_XOR), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2895;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[0];
						      gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2895;
						      _o1[0] = _r2;
						    }
						    _o1[1] = captures[3];
						    _o1[2] = captures[4];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[1];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2895;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_XOR, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2895;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2895:;
					      }
					}
				      }
				      break;
				    }
				  case LSHIFT_EXPR:
				    {
				      tree _q50 = gimple_assign_rhs1 (_a2);
				      _q50 = do_valueize (valueize, _q50);
				      tree _q51 = gimple_assign_rhs2 (_a2);
				      _q51 = do_valueize (valueize, _q51);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q40, _q50, _q51, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[2]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_SHL), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2896;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[0];
						      gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2896;
						      _o1[0] = _r2;
						    }
						    _o1[1] = captures[3];
						    _o1[2] = captures[4];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[1];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2896;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_SHL, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2896;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2896:;
					      }
					}
				      }
				      break;
				    }
				  case RSHIFT_EXPR:
				    {
				      tree _q50 = gimple_assign_rhs1 (_a2);
				      _q50 = do_valueize (valueize, _q50);
				      tree _q51 = gimple_assign_rhs2 (_a2);
				      _q51 = do_valueize (valueize, _q51);
				      {
					tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q40, _q50, _q51, _p3, _p4 };
					{
 tree op_type = TREE_TYPE (captures[2]);
					    if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_SHR), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
					      {
						gimple_seq *lseq = seq;
						if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2897;
						{
						  res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						  {
						    tree _o1[6], _r1;
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[0];
						      gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2897;
						      _o1[0] = _r2;
						    }
						    _o1[1] = captures[3];
						    _o1[2] = captures[4];
						    {
						      tree _o2[1], _r2;
						      _o2[0] = captures[1];
						      gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
						      tem_op.resimplify (lseq, valueize);
						      _r2 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r2) goto next_after_fail2897;
						      _o1[3] = _r2;
						    }
						    _o1[4] = captures[5];
						    _o1[5] = captures[6];
						    gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_SHR, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						    tem_op.resimplify (lseq, valueize);
						    _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						    if (!_r1) goto next_after_fail2897;
						    res_op->ops[0] = _r1;
						  }
						  res_op->resimplify (lseq, valueize);
						  if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
						  return true;
						}
next_after_fail2897:;
					      }
					}
				      }
				      break;
				    }
				  default:;
				  }
			      else if (gcall *_c2 = dyn_cast <gcall *> (_d2))
			        switch (gimple_call_combined_fn (_c2))
				  {
				  case CFN_FMAX:
				    if (gimple_call_num_args (_c2) == 2)
				      {
					tree _q50 = gimple_call_arg (_c2, 0);
					_q50 = do_valueize (valueize, _q50);
					tree _q51 = gimple_call_arg (_c2, 1);
					_q51 = do_valueize (valueize, _q51);
					{
					  tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q40, _q50, _q51, _p3, _p4 };
					  {
 tree op_type = TREE_TYPE (captures[2]);
					      if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_FMAX), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
						{
						  gimple_seq *lseq = seq;
						  if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2898;
						  {
						    res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						    {
						      tree _o1[6], _r1;
						      {
							tree _o2[1], _r2;
							_o2[0] = captures[0];
							gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
							tem_op.resimplify (lseq, valueize);
							_r2 = maybe_push_res_to_seq (&tem_op, lseq);
							if (!_r2) goto next_after_fail2898;
							_o1[0] = _r2;
						      }
						      _o1[1] = captures[3];
						      _o1[2] = captures[4];
						      {
							tree _o2[1], _r2;
							_o2[0] = captures[1];
							gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
							tem_op.resimplify (lseq, valueize);
							_r2 = maybe_push_res_to_seq (&tem_op, lseq);
							if (!_r2) goto next_after_fail2898;
							_o1[3] = _r2;
						      }
						      _o1[4] = captures[5];
						      _o1[5] = captures[6];
						      gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_FMAX, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						      tem_op.resimplify (lseq, valueize);
						      _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r1) goto next_after_fail2898;
						      res_op->ops[0] = _r1;
						    }
						    res_op->resimplify (lseq, valueize);
						    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
						    return true;
						  }
next_after_fail2898:;
						}
					  }
					}
				      }
				    break;
				  case CFN_FMIN:
				    if (gimple_call_num_args (_c2) == 2)
				      {
					tree _q50 = gimple_call_arg (_c2, 0);
					_q50 = do_valueize (valueize, _q50);
					tree _q51 = gimple_call_arg (_c2, 1);
					_q51 = do_valueize (valueize, _q51);
					{
					  tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q40, _q50, _q51, _p3, _p4 };
					  {
 tree op_type = TREE_TYPE (captures[2]);
					      if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_FMIN), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
						{
						  gimple_seq *lseq = seq;
						  if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2899;
						  {
						    res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						    {
						      tree _o1[6], _r1;
						      {
							tree _o2[1], _r2;
							_o2[0] = captures[0];
							gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
							tem_op.resimplify (lseq, valueize);
							_r2 = maybe_push_res_to_seq (&tem_op, lseq);
							if (!_r2) goto next_after_fail2899;
							_o1[0] = _r2;
						      }
						      _o1[1] = captures[3];
						      _o1[2] = captures[4];
						      {
							tree _o2[1], _r2;
							_o2[0] = captures[1];
							gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
							tem_op.resimplify (lseq, valueize);
							_r2 = maybe_push_res_to_seq (&tem_op, lseq);
							if (!_r2) goto next_after_fail2899;
							_o1[3] = _r2;
						      }
						      _o1[4] = captures[5];
						      _o1[5] = captures[6];
						      gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_FMIN, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						      tem_op.resimplify (lseq, valueize);
						      _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r1) goto next_after_fail2899;
						      res_op->ops[0] = _r1;
						    }
						    res_op->resimplify (lseq, valueize);
						    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
						    return true;
						  }
next_after_fail2899:;
						}
					  }
					}
				      }
				    break;
				  case CFN_COPYSIGN:
				    if (gimple_call_num_args (_c2) == 2)
				      {
					tree _q50 = gimple_call_arg (_c2, 0);
					_q50 = do_valueize (valueize, _q50);
					tree _q51 = gimple_call_arg (_c2, 1);
					_q51 = do_valueize (valueize, _q51);
					{
					  tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _q40, _q50, _q51, _p3, _p4 };
					  {
 tree op_type = TREE_TYPE (captures[2]);
					      if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_COPYSIGN), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
						{
						  gimple_seq *lseq = seq;
						  if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2900;
						  {
						    res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
						    {
						      tree _o1[6], _r1;
						      {
							tree _o2[1], _r2;
							_o2[0] = captures[0];
							gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
							tem_op.resimplify (lseq, valueize);
							_r2 = maybe_push_res_to_seq (&tem_op, lseq);
							if (!_r2) goto next_after_fail2900;
							_o1[0] = _r2;
						      }
						      _o1[1] = captures[3];
						      _o1[2] = captures[4];
						      {
							tree _o2[1], _r2;
							_o2[0] = captures[1];
							gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
							tem_op.resimplify (lseq, valueize);
							_r2 = maybe_push_res_to_seq (&tem_op, lseq);
							if (!_r2) goto next_after_fail2900;
							_o1[3] = _r2;
						      }
						      _o1[4] = captures[5];
						      _o1[5] = captures[6];
						      gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_COPYSIGN, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
						      tem_op.resimplify (lseq, valueize);
						      _r1 = maybe_push_res_to_seq (&tem_op, lseq);
						      if (!_r1) goto next_after_fail2900;
						      res_op->ops[0] = _r1;
						    }
						    res_op->resimplify (lseq, valueize);
						    if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
						    return true;
						  }
next_after_fail2900:;
						}
					  }
					}
				      }
				    break;
				  default:;
				  }
			    }
			  break;
		        default:;
		        }
		    }
	          break;
	        }
	      case PLUS_EXPR:
	        {
		  tree _q40 = gimple_assign_rhs1 (_a1);
		  _q40 = do_valueize (valueize, _q40);
		  tree _q41 = gimple_assign_rhs2 (_a1);
		  _q41 = do_valueize (valueize, _q41);
		  if (tree_swap_operands_p (_q40, _q41))
		    std::swap (_q40, _q41);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _p2, _q40, _q41, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[2]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_ADD), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2901;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[0];
				  gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2901;
				  _o1[0] = _r2;
				}
				_o1[1] = captures[3];
				_o1[2] = captures[4];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[1];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2901;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_ADD, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2901;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2901:;
			  }
		    }
		  }
	          break;
	        }
	      case MINUS_EXPR:
	        {
		  tree _q40 = gimple_assign_rhs1 (_a1);
		  _q40 = do_valueize (valueize, _q40);
		  tree _q41 = gimple_assign_rhs2 (_a1);
		  _q41 = do_valueize (valueize, _q41);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _p2, _q40, _q41, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[2]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_SUB), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2902;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[0];
				  gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2902;
				  _o1[0] = _r2;
				}
				_o1[1] = captures[3];
				_o1[2] = captures[4];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[1];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2902;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_SUB, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2902;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2902:;
			  }
		    }
		  }
	          break;
	        }
	      case MULT_EXPR:
	        {
		  tree _q40 = gimple_assign_rhs1 (_a1);
		  _q40 = do_valueize (valueize, _q40);
		  tree _q41 = gimple_assign_rhs2 (_a1);
		  _q41 = do_valueize (valueize, _q41);
		  if (tree_swap_operands_p (_q40, _q41))
		    std::swap (_q40, _q41);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _p2, _q40, _q41, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[2]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_MUL), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2903;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[0];
				  gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2903;
				  _o1[0] = _r2;
				}
				_o1[1] = captures[3];
				_o1[2] = captures[4];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[1];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2903;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_MUL, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2903;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2903:;
			  }
		    }
		  }
	          break;
	        }
	      case TRUNC_DIV_EXPR:
	        {
		  tree _q40 = gimple_assign_rhs1 (_a1);
		  _q40 = do_valueize (valueize, _q40);
		  tree _q41 = gimple_assign_rhs2 (_a1);
		  _q41 = do_valueize (valueize, _q41);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _p2, _q40, _q41, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[2]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_DIV), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2904;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[0];
				  gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2904;
				  _o1[0] = _r2;
				}
				_o1[1] = captures[3];
				_o1[2] = captures[4];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[1];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2904;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_DIV, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2904;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2904:;
			  }
		    }
		  }
	          break;
	        }
	      case TRUNC_MOD_EXPR:
	        {
		  tree _q40 = gimple_assign_rhs1 (_a1);
		  _q40 = do_valueize (valueize, _q40);
		  tree _q41 = gimple_assign_rhs2 (_a1);
		  _q41 = do_valueize (valueize, _q41);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _p2, _q40, _q41, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[2]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_MOD), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2905;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[0];
				  gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2905;
				  _o1[0] = _r2;
				}
				_o1[1] = captures[3];
				_o1[2] = captures[4];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[1];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2905;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_MOD, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2905;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2905:;
			  }
		    }
		  }
	          break;
	        }
	      case RDIV_EXPR:
	        {
		  tree _q40 = gimple_assign_rhs1 (_a1);
		  _q40 = do_valueize (valueize, _q40);
		  tree _q41 = gimple_assign_rhs2 (_a1);
		  _q41 = do_valueize (valueize, _q41);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _p2, _q40, _q41, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[2]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_RDIV), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2906;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[0];
				  gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2906;
				  _o1[0] = _r2;
				}
				_o1[1] = captures[3];
				_o1[2] = captures[4];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[1];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2906;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_RDIV, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2906;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2906:;
			  }
		    }
		  }
	          break;
	        }
	      case MIN_EXPR:
	        {
		  tree _q40 = gimple_assign_rhs1 (_a1);
		  _q40 = do_valueize (valueize, _q40);
		  tree _q41 = gimple_assign_rhs2 (_a1);
		  _q41 = do_valueize (valueize, _q41);
		  if (tree_swap_operands_p (_q40, _q41))
		    std::swap (_q40, _q41);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _p2, _q40, _q41, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[2]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_MIN), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2907;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[0];
				  gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2907;
				  _o1[0] = _r2;
				}
				_o1[1] = captures[3];
				_o1[2] = captures[4];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[1];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2907;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_MIN, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2907;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2907:;
			  }
		    }
		  }
	          break;
	        }
	      case MAX_EXPR:
	        {
		  tree _q40 = gimple_assign_rhs1 (_a1);
		  _q40 = do_valueize (valueize, _q40);
		  tree _q41 = gimple_assign_rhs2 (_a1);
		  _q41 = do_valueize (valueize, _q41);
		  if (tree_swap_operands_p (_q40, _q41))
		    std::swap (_q40, _q41);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _p2, _q40, _q41, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[2]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_MAX), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2908;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[0];
				  gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2908;
				  _o1[0] = _r2;
				}
				_o1[1] = captures[3];
				_o1[2] = captures[4];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[1];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2908;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_MAX, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2908;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2908:;
			  }
		    }
		  }
	          break;
	        }
	      case BIT_AND_EXPR:
	        {
		  tree _q40 = gimple_assign_rhs1 (_a1);
		  _q40 = do_valueize (valueize, _q40);
		  tree _q41 = gimple_assign_rhs2 (_a1);
		  _q41 = do_valueize (valueize, _q41);
		  if (tree_swap_operands_p (_q40, _q41))
		    std::swap (_q40, _q41);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _p2, _q40, _q41, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[2]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_AND), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2909;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[0];
				  gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2909;
				  _o1[0] = _r2;
				}
				_o1[1] = captures[3];
				_o1[2] = captures[4];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[1];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2909;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_AND, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2909;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2909:;
			  }
		    }
		  }
	          break;
	        }
	      case BIT_IOR_EXPR:
	        {
		  tree _q40 = gimple_assign_rhs1 (_a1);
		  _q40 = do_valueize (valueize, _q40);
		  tree _q41 = gimple_assign_rhs2 (_a1);
		  _q41 = do_valueize (valueize, _q41);
		  if (tree_swap_operands_p (_q40, _q41))
		    std::swap (_q40, _q41);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _p2, _q40, _q41, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[2]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_IOR), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2910;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[0];
				  gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2910;
				  _o1[0] = _r2;
				}
				_o1[1] = captures[3];
				_o1[2] = captures[4];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[1];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2910;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_IOR, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2910;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2910:;
			  }
		    }
		  }
	          break;
	        }
	      case BIT_XOR_EXPR:
	        {
		  tree _q40 = gimple_assign_rhs1 (_a1);
		  _q40 = do_valueize (valueize, _q40);
		  tree _q41 = gimple_assign_rhs2 (_a1);
		  _q41 = do_valueize (valueize, _q41);
		  if (tree_swap_operands_p (_q40, _q41))
		    std::swap (_q40, _q41);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _p2, _q40, _q41, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[2]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_XOR), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2911;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[0];
				  gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2911;
				  _o1[0] = _r2;
				}
				_o1[1] = captures[3];
				_o1[2] = captures[4];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[1];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2911;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_XOR, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2911;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2911:;
			  }
		    }
		  }
	          break;
	        }
	      case LSHIFT_EXPR:
	        {
		  tree _q40 = gimple_assign_rhs1 (_a1);
		  _q40 = do_valueize (valueize, _q40);
		  tree _q41 = gimple_assign_rhs2 (_a1);
		  _q41 = do_valueize (valueize, _q41);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _p2, _q40, _q41, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[2]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_SHL), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2912;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[0];
				  gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2912;
				  _o1[0] = _r2;
				}
				_o1[1] = captures[3];
				_o1[2] = captures[4];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[1];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2912;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_SHL, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2912;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2912:;
			  }
		    }
		  }
	          break;
	        }
	      case RSHIFT_EXPR:
	        {
		  tree _q40 = gimple_assign_rhs1 (_a1);
		  _q40 = do_valueize (valueize, _q40);
		  tree _q41 = gimple_assign_rhs2 (_a1);
		  _q41 = do_valueize (valueize, _q41);
		  {
		    tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _p2, _q40, _q41, _p3, _p4 };
		    {
 tree op_type = TREE_TYPE (captures[2]);
			if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_SHR), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
			  {
			    gimple_seq *lseq = seq;
			    if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2913;
			    {
			      res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
			      {
				tree _o1[6], _r1;
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[0];
				  gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2913;
				  _o1[0] = _r2;
				}
				_o1[1] = captures[3];
				_o1[2] = captures[4];
				{
				  tree _o2[1], _r2;
				  _o2[0] = captures[1];
				  gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				  tem_op.resimplify (lseq, valueize);
				  _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r2) goto next_after_fail2913;
				  _o1[3] = _r2;
				}
				_o1[4] = captures[5];
				_o1[5] = captures[6];
				gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_SHR, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				tem_op.resimplify (lseq, valueize);
				_r1 = maybe_push_res_to_seq (&tem_op, lseq);
				if (!_r1) goto next_after_fail2913;
				res_op->ops[0] = _r1;
			      }
			      res_op->resimplify (lseq, valueize);
			      if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
			      return true;
			    }
next_after_fail2913:;
			  }
		    }
		  }
	          break;
	        }
	      default:;
	      }
	  else if (gcall *_c1 = dyn_cast <gcall *> (_d1))
	    switch (gimple_call_combined_fn (_c1))
	      {
	      case CFN_FMAX:
	        if (gimple_call_num_args (_c1) == 2)
	          {
		    tree _q40 = gimple_call_arg (_c1, 0);
		    _q40 = do_valueize (valueize, _q40);
		    tree _q41 = gimple_call_arg (_c1, 1);
		    _q41 = do_valueize (valueize, _q41);
		    {
		      tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _p2, _q40, _q41, _p3, _p4 };
		      {
 tree op_type = TREE_TYPE (captures[2]);
			  if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_FMAX), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
			    {
			      gimple_seq *lseq = seq;
			      if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2914;
			      {
				res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
				{
				  tree _o1[6], _r1;
				  {
				    tree _o2[1], _r2;
				    _o2[0] = captures[0];
				    gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
				    tem_op.resimplify (lseq, valueize);
				    _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				    if (!_r2) goto next_after_fail2914;
				    _o1[0] = _r2;
				  }
				  _o1[1] = captures[3];
				  _o1[2] = captures[4];
				  {
				    tree _o2[1], _r2;
				    _o2[0] = captures[1];
				    gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				    tem_op.resimplify (lseq, valueize);
				    _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				    if (!_r2) goto next_after_fail2914;
				    _o1[3] = _r2;
				  }
				  _o1[4] = captures[5];
				  _o1[5] = captures[6];
				  gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_FMAX, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				  tem_op.resimplify (lseq, valueize);
				  _r1 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r1) goto next_after_fail2914;
				  res_op->ops[0] = _r1;
				}
				res_op->resimplify (lseq, valueize);
				if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
				return true;
			      }
next_after_fail2914:;
			    }
		      }
		    }
	          }
	        break;
	      case CFN_FMIN:
	        if (gimple_call_num_args (_c1) == 2)
	          {
		    tree _q40 = gimple_call_arg (_c1, 0);
		    _q40 = do_valueize (valueize, _q40);
		    tree _q41 = gimple_call_arg (_c1, 1);
		    _q41 = do_valueize (valueize, _q41);
		    {
		      tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _p2, _q40, _q41, _p3, _p4 };
		      {
 tree op_type = TREE_TYPE (captures[2]);
			  if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_FMIN), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
			    {
			      gimple_seq *lseq = seq;
			      if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2915;
			      {
				res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
				{
				  tree _o1[6], _r1;
				  {
				    tree _o2[1], _r2;
				    _o2[0] = captures[0];
				    gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
				    tem_op.resimplify (lseq, valueize);
				    _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				    if (!_r2) goto next_after_fail2915;
				    _o1[0] = _r2;
				  }
				  _o1[1] = captures[3];
				  _o1[2] = captures[4];
				  {
				    tree _o2[1], _r2;
				    _o2[0] = captures[1];
				    gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				    tem_op.resimplify (lseq, valueize);
				    _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				    if (!_r2) goto next_after_fail2915;
				    _o1[3] = _r2;
				  }
				  _o1[4] = captures[5];
				  _o1[5] = captures[6];
				  gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_FMIN, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				  tem_op.resimplify (lseq, valueize);
				  _r1 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r1) goto next_after_fail2915;
				  res_op->ops[0] = _r1;
				}
				res_op->resimplify (lseq, valueize);
				if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
				return true;
			      }
next_after_fail2915:;
			    }
		      }
		    }
	          }
	        break;
	      case CFN_COPYSIGN:
	        if (gimple_call_num_args (_c1) == 2)
	          {
		    tree _q40 = gimple_call_arg (_c1, 0);
		    _q40 = do_valueize (valueize, _q40);
		    tree _q41 = gimple_call_arg (_c1, 1);
		    _q41 = do_valueize (valueize, _q41);
		    {
		      tree captures[7] ATTRIBUTE_UNUSED = { _p0, _p1, _p2, _q40, _q41, _p3, _p4 };
		      {
 tree op_type = TREE_TYPE (captures[2]);
			  if (vectorized_internal_fn_supported_p (as_internal_fn (CFN_COND_LEN_COPYSIGN), op_type)
 && is_truth_type_for (op_type, TREE_TYPE (captures[0]))
 && single_use (captures[2])
)
			    {
			      gimple_seq *lseq = seq;
			      if (UNLIKELY (!dbg_cnt (match))) goto next_after_fail2916;
			      {
				res_op->set_op (VIEW_CONVERT_EXPR, type, 1);
				{
				  tree _o1[6], _r1;
				  {
				    tree _o2[1], _r2;
				    _o2[0] = captures[0];
				    gimple_match_op tem_op (res_op->cond.any_else (), BIT_NOT_EXPR, TREE_TYPE (_o2[0]), _o2[0]);
				    tem_op.resimplify (lseq, valueize);
				    _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				    if (!_r2) goto next_after_fail2916;
				    _o1[0] = _r2;
				  }
				  _o1[1] = captures[3];
				  _o1[2] = captures[4];
				  {
				    tree _o2[1], _r2;
				    _o2[0] = captures[1];
				    gimple_match_op tem_op (res_op->cond.any_else (), VIEW_CONVERT_EXPR, op_type, _o2[0]);
				    tem_op.resimplify (lseq, valueize);
				    _r2 = maybe_push_res_to_seq (&tem_op, lseq);
				    if (!_r2) goto next_after_fail2916;
				    _o1[3] = _r2;
				  }
				  _o1[4] = captures[5];
				  _o1[5] = captures[6];
				  gimple_match_op tem_op (res_op->cond.any_else (), CFN_COND_LEN_COPYSIGN, TREE_TYPE (_o1[1]), _o1[0], _o1[1], _o1[2], _o1[3], _o1[4], _o1[5]);
				  tem_op.resimplify (lseq, valueize);
				  _r1 = maybe_push_res_to_seq (&tem_op, lseq);
				  if (!_r1) goto next_after_fail2916;
				  res_op->ops[0] = _r1;
				}
				res_op->resimplify (lseq, valueize);
				if (UNLIKELY (debug_dump)) gimple_dump_logs ("match.pd", 1273, __FILE__, __LINE__, true);
				return true;
			      }
next_after_fail2916:;
			    }
		      }
		    }
	          }
	        break;
	      default:;
	      }
        }
      break;
    default:;
    }
  switch (TREE_CODE (_p1))
    {
    case SSA_NAME:
      if (gimple *_d1 = get_def (valueize, _p1))
        {
	  if (gassign *_a1 = dyn_cast <gassign *> (_d1))
	    switch (gimple_assign_rhs_code (_a1))
	      {
	      case VIEW_CONVERT_EXPR:
	        {
		  tree _q30 = TREE_OPERAND (gimple_assign_rhs1 (_a1), 0);
		  if ((TREE_CODE (_q30) == SSA_NAME
		       || is_gimple_min_invariant (_q30)))
		    {
		      _q30 = do_valueize (valueize, _q30);
		      switch (TREE_CODE (_q30))
		        {
			case SSA_NAME:
			  if (gimple *_d2 = get_def (valueize, _q30))
			    {
			      if (gcall *_c2 = dyn_cast <gcall *> (_d2))
			        switch (gimple_call_combined_fn (_c2))
				  {
				  case CFN_FMA:
				    if (gimple_call_num_args (_c2) == 3)
				      {
					tree _q40 = gimple_call_arg (_c2, 0);
					_q40 = do_valueize (valueize, _q40);
					tree _q41 = gimple_call_arg (_c2, 1);
					_q41 = do_valueize (valueize, _q41);
					tree _q42 = gimple_call_arg (_c2, 2);
					_q42 = do_valueize (valueize, _q42);
					if (tree_swap_operands_p (_q40, _q41))
					  std::swap (_q40, _q41);
					{
					  tree captures[8] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _q41, _q42, _p2, _p3, _p4 };
					  if (gimple_simplify_689 (res_op, seq, valueize, type, captures, CFN_FMA, CFN_COND_LEN_FMA))
					    return true;
					}
				      }
				    break;
				  case CFN_FMS:
				    if (gimple_call_num_args (_c2) == 3)
				      {
					tree _q40 = gimple_call_arg (_c2, 0);
					_q40 = do_valueize (valueize, _q40);
					tree _q41 = gimple_call_arg (_c2, 1);
					_q41 = do_valueize (valueize, _q41);
					tree _q42 = gimple_call_arg (_c2, 2);
					_q42 = do_valueize (valueize, _q42);
					if (tree_swap_operands_p (_q40, _q41))
					  std::swap (_q40, _q41);
					{
					  tree captures[8] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _q41, _q42, _p2, _p3, _p4 };
					  if (gimple_simplify_689 (res_op, seq, valueize, type, captures, CFN_FMS, CFN_COND_LEN_FMS))
					    return true;
					}
				      }
				    break;
				  case CFN_FNMA:
				    if (gimple_call_num_args (_c2) == 3)
				      {
					tree _q40 = gimple_call_arg (_c2, 0);
					_q40 = do_valueize (valueize, _q40);
					tree _q41 = gimple_call_arg (_c2, 1);
					_q41 = do_valueize (valueize, _q41);
					tree _q42 = gimple_call_arg (_c2, 2);
					_q42 = do_valueize (valueize, _q42);
					if (tree_swap_operands_p (_q40, _q41))
					  std::swap (_q40, _q41);
					{
					  tree captures[8] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _q41, _q42, _p2, _p3, _p4 };
					  if (gimple_simplify_689 (res_op, seq, valueize, type, captures, CFN_FNMA, CFN_COND_LEN_FNMA))
					    return true;
					}
				      }
				    break;
				  case CFN_FNMS:
				    if (gimple_call_num_args (_c2) == 3)
				      {
					tree _q40 = gimple_call_arg (_c2, 0);
					_q40 = do_valueize (valueize, _q40);
					tree _q41 = gimple_call_arg (_c2, 1);
					_q41 = do_valueize (valueize, _q41);
					tree _q42 = gimple_call_arg (_c2, 2);
					_q42 = do_valueize (valueize, _q42);
					if (tree_swap_operands_p (_q40, _q41))
					  std::swap (_q40, _q41);
					{
					  tree captures[8] ATTRIBUTE_UNUSED = { _p0, _q30, _q40, _q41, _q42, _p2, _p3, _p4 };
					  if (gimple_simplify_689 (res_op, seq, valueize, type, captures, CFN_FNMS, CFN_COND_LEN_FNMS))
					    return true;
					}
				      }
				    break;
				  default:;
				  }
			    }
			  break;
		        default:;
		        }
		    }
	          break;
	        }
	      default:;
	      }
	  else if (gcall *_c1 = dyn_cast <gcall *> (_d1))
	    switch (gimple_call_combined_fn (_c1))
	      {
	      case CFN_FMA:
	        if (gimple_call_num_args (_c1) == 3)
	          {
		    tree _q30 = gimple_call_arg (_c1, 0);
		    _q30 = do_valueize (valueize, _q30);
		    tree _q31 = gimple_call_arg (_c1, 1);
		    _q31 = do_valueize (valueize, _q31);
		    tree _q32 = gimple_call_arg (_c1, 2);
		    _q32 = do_valueize (valueize, _q32);
		    if (tree_swap_operands_p (_q30, _q31))
		      std::swap (_q30, _q31);
		    {
		      tree captures[8] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _q32, _p2, _p3, _p4 };
		      if (gimple_simplify_689 (res_op, seq, valueize, type, captures, CFN_FMA, CFN_COND_LEN_FMA))
		        return true;
		    }
	          }
	        break;
	      case CFN_FMS:
	        if (gimple_call_num_args (_c1) == 3)
	          {
		    tree _q30 = gimple_call_arg (_c1, 0);
		    _q30 = do_valueize (valueize, _q30);
		    tree _q31 = gimple_call_arg (_c1, 1);
		    _q31 = do_valueize (valueize, _q31);
		    tree _q32 = gimple_call_arg (_c1, 2);
		    _q32 = do_valueize (valueize, _q32);
		    if (tree_swap_operands_p (_q30, _q31))
		      std::swap (_q30, _q31);
		    {
		      tree captures[8] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _q32, _p2, _p3, _p4 };
		      if (gimple_simplify_689 (res_op, seq, valueize, type, captures, CFN_FMS, CFN_COND_LEN_FMS))
		        return true;
		    }
	          }
	        break;
	      case CFN_FNMA:
	        if (gimple_call_num_args (_c1) == 3)
	          {
		    tree _q30 = gimple_call_arg (_c1, 0);
		    _q30 = do_valueize (valueize, _q30);
		    tree _q31 = gimple_call_arg (_c1, 1);
		    _q31 = do_valueize (valueize, _q31);
		    tree _q32 = gimple_call_arg (_c1, 2);
		    _q32 = do_valueize (valueize, _q32);
		    if (tree_swap_operands_p (_q30, _q31))
		      std::swap (_q30, _q31);
		    {
		      tree captures[8] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _q32, _p2, _p3, _p4 };
		      if (gimple_simplify_689 (res_op, seq, valueize, type, captures, CFN_FNMA, CFN_COND_LEN_FNMA))
		        return true;
		    }
	          }
	        break;
	      case CFN_FNMS:
	        if (gimple_call_num_args (_c1) == 3)
	          {
		    tree _q30 = gimple_call_arg (_c1, 0);
		    _q30 = do_valueize (valueize, _q30);
		    tree _q31 = gimple_call_arg (_c1, 1);
		    _q31 = do_valueize (valueize, _q31);
		    tree _q32 = gimple_call_arg (_c1, 2);
		    _q32 = do_valueize (valueize, _q32);
		    if (tree_swap_operands_p (_q30, _q31))
		      std::swap (_q30, _q31);
		    {
		      tree captures[8] ATTRIBUTE_UNUSED = { _p0, _p1, _q30, _q31, _q32, _p2, _p3, _p4 };
		      if (gimple_simplify_689 (res_op, seq, valueize, type, captures, CFN_FNMS, CFN_COND_LEN_FNMS))
		        return true;
		    }
	          }
	        break;
	      default:;
	      }
        }
      break;
    default:;
    }
  return false;
}
#pragma GCC diagnostic pop

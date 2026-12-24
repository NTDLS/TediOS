////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_HISTORY_CPP_
#define _GIT_HISTORY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The classes Commit and History of Repository.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Repository.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The value of a line at the start of a commit, up to its end. NULL if there is none.
static const char *FindHeader(const char *sText, const char *sName, uint *pLength)
{
	const uint uName = strlen(sName);
	while(*sText && *sText != '\n')
	{
		uint uLength = 0;
		while(sText[uLength] && sText[uLength] != '\n')
		{
			uLength++;
		}
		if(uLength > uName && strncmp(sText, sName, uName) == 0 && sText[uName] == ' ')
		{
			*pLength = uLength - uName - 1;
			return sText + uName + 1;
		}
		sText += uLength + (sText[uLength] ? 1 : 0);
	}
	*pLength = 0;
	return NULL;
}

bool Commit::Load(ObjectStore *pObjects, const OBJECTID *pId)
{
	char sZone[8], sPerson[8];
	uint uLength;
	this->Id = *pId;
	this->Parents.Cut(0);
	this->sMessage = "";
	if(!pObjects->Read(pId, OBJECT_COMMIT, &this->Raw))
	{
		return false;
	}
	const char *sText = this->Raw.Text();
	const char *sTree = FindHeader(sText, "tree", &uLength);
	if(!sTree || !ParseId(sTree, &this->Tree))
	{
		char sId[ID_TEXT_SIZE];
		return Fail("The commit %s is damaged.", FormatId(pId, sId));
	}
	OBJECTID Parent;
	const char *sParent = sTree + uLength + 1;
	while(strncmp(sParent, "parent ", 7) == 0 && ParseId(sParent + 7, &Parent))
	{
		this->Parents.Add(Parent);
		sParent += 7 + ID_BYTES * 2 + 1;
	}
	this->GetPerson("committer", sPerson, sizeof(sPerson), &this->uTime, sZone);
	for(; *sText; sText++)
	{
		if(sText[0] == '\n' && sText[1] == '\n')
		{
			this->sMessage = sText + 2;
			break;
		}
	}
	return true;
}

void Commit::GetPerson(const char *sWhich, char *sOut, uint uSize, uint *pTime, char *sZone) const
{
	uint uLength;
	const char *sLine = FindHeader(this->Raw.Text(), sWhich, &uLength);
	*pTime = 0;
	strcpy(sZone, "+0000");
	sOut[0] = '\0';
	if(!sLine)
	{
		return;
	}
	uint uEnd = uLength;
	while(uEnd && sLine[uEnd - 1] != '>')
	{
		uEnd--;
	}
	const uint uCopy = (uEnd < uSize) ? uEnd : uSize - 1;
	memcpy(sOut, sLine, uCopy);
	sOut[uCopy] = '\0';

	uint uAt = uEnd;
	while(uAt < uLength && sLine[uAt] == ' ')
	{
		uAt++;
	}
	for(; uAt < uLength && isdigit(sLine[uAt]); uAt++)
	{
		*pTime = *pTime * 10 + (uint)(sLine[uAt] - '0');
	}
	if(uAt + 6 <= uLength && (sLine[uAt + 1] == '+' || sLine[uAt + 1] == '-'))
	{
		memcpy(sZone, sLine + uAt + 1, 5);
		sZone[5] = '\0';
	}
}

void Commit::GetSubject(char *sOut, uint uSize) const
{
	const char *sFrom = this->sMessage;
	uint uLength = 0;
	while(*sFrom == '\n')
	{
		sFrom++;
	}
	while(*sFrom && *sFrom != '\n' && uLength < uSize - 1)
	{
		sOut[uLength++] = *sFrom++;
	}
	sOut[uLength] = '\0';
	RTrim(sOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

History::History(Repository *pOwner)
{
	this->pRepository = pOwner;
	this->bFailed = false;
}

History::~History(void)
{
}

//Reads a commit, unless that was done already.
bool History::Load(uint uNode)
{
	if(this->Nodes[uNode].bLoaded)
	{
		return true;
	}
	Commit Here;
	const OBJECTID Id = *this->Ids[uNode];
	if(!Here.Load(&this->pRepository->Objects, &Id))
	{
		return false;
	}
	const uint uFirst = this->Parents.Count();
	uint uCount = 0;
	if(!this->pRepository->IsShallow(&Id))
	{
		for(; uCount < Here.Parents.Count(); uCount++)
		{
			const uint uParent = this->Ids.Add(&Here.Parents[uCount]);
			if(uParent == this->Nodes.Count())
			{
				NODE Node;
				memset(&Node, 0, sizeof(Node));
				this->Nodes.Add(Node);
			}
			this->Parents.Add(uParent);
		}
	}
	NODE *pNode = &this->Nodes[uNode];
	pNode->uTime = Here.uTime;
	pNode->uFirstParent = uFirst;
	pNode->uParents = uCount;
	pNode->bLoaded = true;
	return true;
}

void History::Push(uint uNode)
{
	uint uAt = this->Queue.Count();
	this->Queue.Add(uNode);
	while(uAt && this->Nodes[this->Queue[(uAt - 1) / 2]].uTime < this->Nodes[uNode].uTime)
	{
		this->Queue[uAt] = this->Queue[(uAt - 1) / 2];
		uAt = (uAt - 1) / 2;
	}
	this->Queue[uAt] = uNode;
	this->Nodes[uNode].bQueued = true;
}

uint History::Pop(void)
{
	const uint uTop = this->Queue[0];
	const uint uLast = this->Queue[this->Queue.Count() - 1];
	this->Queue.Cut(this->Queue.Count() - 1);
	const uint uCount = this->Queue.Count();
	uint uAt = 0;
	while(uCount)
	{
		uint uChild = uAt * 2 + 1;
		if(uChild >= uCount)
		{
			break;
		}
		if(uChild + 1 < uCount && this->Nodes[this->Queue[uChild + 1]].uTime > this->Nodes[this->Queue[uChild]].uTime)
		{
			uChild++;
		}
		if(this->Nodes[this->Queue[uChild]].uTime <= this->Nodes[uLast].uTime)
		{
			break;
		}
		this->Queue[uAt] = this->Queue[uChild];
		uAt = uChild;
	}
	if(uCount)
	{
		this->Queue[uAt] = uLast;
	}
	this->Nodes[uTop].bQueued = false;
	return uTop;
}

void History::Add(const OBJECTID *pId, uint uBits)
{
	const uint uNode = this->Ids.Add(pId);
	if(uNode == this->Nodes.Count())
	{
		NODE Node;
		memset(&Node, 0, sizeof(Node));
		this->Nodes.Add(Node);
	}
	const bool bNew = !this->Nodes[uNode].bSeen || (this->Nodes[uNode].uBits & uBits) != uBits;
	if(!this->Load(uNode))
	{
		this->bFailed = true;
		return;
	}
	this->Nodes[uNode].uBits |= uBits;
	this->Nodes[uNode].bSeen = true;
	if(bNew && !this->Nodes[uNode].bQueued)
	{
		this->Push(uNode);
	}
}

bool History::Next(OBJECTID *pOut, uint *pBits, uint uStopAt)
{
	this->bFailed = this->bFailed || Cancelled();
	if(!this->Queue.Count() || this->bFailed)
	{
		return false;
	}
	if(uStopAt)
	{
		uint uIndex = 0;
		while(uIndex < this->Queue.Count() && (this->Nodes[this->Queue[uIndex]].uBits & uStopAt) == uStopAt)
		{
			uIndex++;
		}
		if(uIndex == this->Queue.Count())
		{
			return false;
		}
	}
	const uint uNode = this->Pop();
	const NODE Node = this->Nodes[uNode];
	*pOut = *this->Ids[uNode];
	*pBits = Node.uBits;
	for(uint uParent = 0; uParent < Node.uParents; uParent++)
	{
		const uint uId = this->Parents[Node.uFirstParent + uParent];
		if(!this->Nodes[uId].bSeen || (this->Nodes[uId].uBits & Node.uBits) != Node.uBits)
		{
			const OBJECTID Parent = *this->Ids[uId];
			this->Add(&Parent, Node.uBits);
			if(this->bFailed)
			{
				return false;	//It is missing.
			}
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

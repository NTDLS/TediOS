////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SURFACESCAN_CPP_
#define _SURFACESCAN_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/Application/API.h"

#include "SurfaceScan.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SurfaceScan::SurfaceScan(void)
{
	this->pBuffer = NULL;
	this->pBad = NULL;
	this->uBad = 0;
	this->uMaxBad = 0;
	this->uTotal = 0;
	this->uPosition = 0;
	this->bFailed = false;
}

SurfaceScan::~SurfaceScan(void)
{
	free(this->pBuffer);
	free(this->pBad);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SurfaceScan::Start(DiskChecker *pChecker)
{
	this->pChecker = pChecker;
	this->uBlockSize = pChecker->Totals()->uBlockSize;
	this->uTotal = pChecker->Totals()->uTotalBlocks;
	return (this->pBuffer = (byte *)malloc(CHECK_BUFFER_SIZE)) != NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SurfaceScan::Step(void)
{
	if(this->uPosition >= this->uTotal || this->bFailed)
	{
		return false;
	}
	if(this->pChecker->BlockState(this->uPosition) == SFSMAP_BAD)
	{
		this->uPosition++;
		return true;
	}

	//As many as fit in the buffer, up to the next bad one.
	uint uCount = CHECK_BUFFER_SIZE / this->uBlockSize;
	uCount = (uCount > SFS_MAX_READ_BLOCKS) ? SFS_MAX_READ_BLOCKS : uCount;
	uCount = (uCount > this->uTotal - this->uPosition) ? this->uTotal - this->uPosition : uCount;
	for(uint uIndex = 1; uIndex < uCount; uIndex++)
	{
		if(this->pChecker->BlockState(this->uPosition + uIndex) == SFSMAP_BAD)
		{
			uCount = uIndex;
		}
	}

	if(!FileSystem::ReadBlocks(this->pChecker->Root(), this->uPosition, uCount, this->pBuffer))
	{
		//At least one of them is bad. Find out which.
		for(uint uIndex = 0; uIndex < uCount; uIndex++)
		{
			if(!FileSystem::ReadBlocks(this->pChecker->Root(), this->uPosition + uIndex, 1, this->pBuffer)
				&& !this->AddBad(this->uPosition + uIndex))
			{
				this->bFailed = true;
				return false;
			}
		}
	}
	this->uPosition += uCount;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SurfaceScan::AddBad(uint uBlock)
{
	if(this->uBad == this->uMaxBad)
	{
		const uint uMax = this->uMaxBad ? this->uMaxBad * 2 : 64;
		uint *pNew = (uint *)realloc(this->pBad, uMax * sizeof(uint));
		if(!pNew)
		{
			return false;
		}
		this->pBad = pNew;
		this->uMaxBad = uMax;
	}
	this->pBad[this->uBad++] = uBlock;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SurfaceScan::Failed(void)
{
	return this->bFailed;
}

uint SurfaceScan::Position(void)
{
	return this->uPosition;
}

uint SurfaceScan::Total(void)
{
	return this->uTotal;
}

uint SurfaceScan::BadCount(void)
{
	return this->uBad;
}

const uint *SurfaceScan::BadBlocks(void)
{
	return this->pBad;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

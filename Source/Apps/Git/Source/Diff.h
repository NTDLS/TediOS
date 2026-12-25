////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_DIFF_H_
#define _GIT_DIFF_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    LineDiff: which lines are different between two texts, with as few as possible, by the method of Eugene Myers. PrintPatch() displays that
        like "git diff" does, and MergeTexts() uses it to put the changes of two people together.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "GitCommon.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class LineDiff {
public:
	struct LINE {
		const char *pText;
		uint uLength;		//With its line break. The last one of a file can be without.
		uint uKind;			//The same for all lines that are the same.
	};

	LineDiff(void);
	~LineDiff(void);

	void Compare(const ByteBuffer *pOld, const ByteBuffer *pNew);	//Both must stay until this object is gone.
	bool OldChanged(uint uLine) const { return this->pOldChanged[uLine + 1] != 0; }	//It is not in the new one.
	bool NewChanged(uint uLine) const { return this->pNewChanged[uLine + 1] != 0; }
	uint Removed(void) const;		//How many lines.
	uint Added(void) const;

	PodList<LINE> Old;
	PodList<LINE> New;

private:
	LineDiff(const LineDiff &);
	LineDiff &operator=(const LineDiff &);

	void Split(const ByteBuffer *pText, PodList<LINE> *pOut);
	void Classify(void);
	void Search(int iOldStart, int iOldEnd, int iNewStart, int iNewEnd);
	void FindMiddle(int iOldStart, int iOldEnd, int iNewStart, int iNewEnd, int *pOld, int *pNew);
	static void Shift(PodList<LINE> *pLines, byte *pChanged);

	byte *pOldChanged;		//One more at both ends, always 0.
	byte *pNewChanged;
	int *pForward;			//How far each diagonal goes, from the start and from the end.
	int *pBackward;
};

bool IsBinary(const ByteBuffer *pData);

//The changes with three lines around them. pOld or pNew is NULL for a file that was added or deleted.
void PrintPatch(const ByteBuffer *pOld, const ByteBuffer *pNew);

//Puts the changes from pBase to pOurs and from pBase to pTheirs together. Where both changed the same lines, both are in it with lines
//	"<<<<<<<" around them. Returns how many times that happened.
uint MergeTexts(const ByteBuffer *pBase, const ByteBuffer *pOurs, const ByteBuffer *pTheirs, const char *sTheirs, ByteBuffer *pOut);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

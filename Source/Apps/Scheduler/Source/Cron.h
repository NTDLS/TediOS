////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCHEDULER_CRON_H_
#define _SCHEDULER_CRON_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A cron expression: the minutes at which something happens. It has five fields:

        minute (0-59)  hour (0-23)  day of the month (1-31)  month (1-12 or jan-dec)  day of the week (0-7 or sun-sat)

    Each is * for all, a number, a range 1-5, a step 8-18/2 (also after a star), or several of these with commas. Sunday is both 0
        and 7. When neither of the two days is *, one of them is enough, as in other crons: "0 0 13 * 5" is each 13th
        and each Friday. Short forms: @hourly, @daily or @midnight, @weekly, @monthly, @yearly or @annually, and
        @startup or @reboot for once when the scheduler starts.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct MINUTE {	//A time without seconds.
	int iYear;
	int iMonth;		//1 to 12.
	int iDay;		//1 to 31.
	int iHour;
	int iMinute;
};

//Minutes since 1970-01-01 00:00, to compare times.
int MinuteNumber(const MINUTE *pTime);
MINUTE CurrentMinute(void);

class CronExpression {

public:
	CronExpression(void);

	bool Parse(const char *sText, char *sError, uint uErrorSize);	//False: sError says what is wrong.
	bool AtStartup(void) const { return this->bStartup; }
	bool Matches(const MINUTE *pTime) const;
	bool Next(const MINUTE *pFrom, MINUTE *pOut) const;	//The first one after pFrom. False if there is none, like February 30th.

private:
	bool MatchesDay(int iYear, int iMonth, int iDay) const;

	uint uMinutes[2];	//A bit for each.
	uint uHours;
	uint uDays;
	uint uMonths;
	uint uWeekDays;		//Bit 0 is Sunday.
	bool bAnyDay;		//The field starts with *: then only the other day counts.
	bool bAnyWeekDay;
	bool bStartup;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

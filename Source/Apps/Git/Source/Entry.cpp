////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_ENTRY_CPP_
#define _GIT_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Git: clones repositories, and works with them. It reads and writes the same files as Git on other systems, so a repository can go from one
        to the other on a disk.

    Arguments.cpp has the options, and the files *Commands.cpp the commands. Those use Repository (commits, branches and settings), WorkTree
        (the files), Merge and Remote (other repositories, over Transport). ObjectStore is at the bottom of it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Commands.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct COMMANDINFO {
	const char *sName;
	COMMAND pFunction;
};

static const COMMANDINFO gCommands[] = {
	{ "init", CommandInit }, { "clone", CommandClone }, { "fetch", CommandFetch }, { "pull", CommandPull }, { "push", CommandPush },
	{ "remote", CommandRemote }, { "ls-remote", CommandLsRemote }, { "config", CommandConfig }, { "status", CommandStatus }, { "add", CommandAdd },
	{ "rm", CommandRemove }, { "mv", CommandMove }, { "restore", CommandRestore }, { "reset", CommandReset }, { "ls-files", CommandLsFiles },
	{ "branch", CommandBranch }, { "checkout", CommandCheckout }, { "switch", CommandSwitch }, { "merge", CommandMerge }, { "tag", CommandTag },
	{ "commit", CommandCommit }, { "log", CommandLog }, { "show", CommandShow }, { "diff", CommandDiff }, { "rev-parse", CommandRevParse },
	{ "cat-file", CommandCatFile }
};

static const char gsHelp[] =
	"git <command> [options]\n\n"
	"  clone <address> [directory] [-b branch] [--depth n]   Get a repository\n"
	"  init [directory] [-b branch] [--bare]                 Make a new one\n\n"
	"  status [-s]                       What has changed\n"
	"  diff [--cached] [--stat] [commit [commit]] [files]    The lines that changed\n"
	"  add <files> | -A | -u             Take changes into the next commit\n"
	"  rm [-r] [--cached] [-f] <files>   Delete files\n"
	"  mv <from> <to>                    Rename a file or directory\n"
	"  restore [--staged] [--source commit] <files>          Undo changes of files\n"
	"  commit [-m text] [-a] [--amend]   Make a commit, without -m in an editor\n"
	"  reset [--soft|--mixed|--hard] [commit]                Go back to a commit\n\n"
	"  log [-n number] [--oneline] [--stat] [-p] [--all] [a..b] [files]\n"
	"  show [commit | commit:file]       A commit with its changes, or a file of it\n"
	"  branch [-a] [-v] | <name> [start] | -d <name> | -m [old] <new> | -u <remote/branch>\n"
	"  switch <branch> | -c <new> [start] | --detach <commit>\n"
	"  checkout <branch> | -b <new> | [commit] -- <files>\n"
	"  merge <branch> [--ff-only] [--no-commit] | --abort\n"
	"  tag [<name> [commit]] [-m text] | -d <name>\n\n"
	"  fetch [remote [branch]] [-p] [--tags] [--all] [--depth n] [--unshallow]\n"
	"  pull [remote [branch]] [--ff-only]                    Fetch, and then merge\n"
	"  push [remote [branch[:name]]] [-u] [-f] [--tags] | -d <remote> <branch>\n"
	"  remote [-v] | add <name> <address> | set-url | get-url | remove <name>\n"
	"  config [--global] <name> [value] | --unset <name> | --list\n"
	"  ls-files, ls-remote, rev-parse, cat-file              For scripts\n\n"
	"Before the first commit:\n"
	"  git config --global user.name \"Your name\"\n"
	"  git config --global user.email you@example.com\n\n"
	"--no-pager before the command displays everything without waiting.\n";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int RunCommand(void)
{
	const char *sArguments = GetArguments();
	const char *sNext = sArguments;
	char sName[64];
	bool bFound = NextArgument(&sNext, sName, sizeof(sName));
	if(bFound && strcmp(sName, "--no-pager") == 0)
	{
		Output::DisablePager();
		bFound = NextArgument(&sNext, sName, sizeof(sName));
	}
	if(!bFound || strcmp(sName, "help") == 0 || strcmp(sName, "--help") == 0 || strcmp(sName, "-h") == 0 || strcmp(sName, "/?") == 0)
	{
		Output::StartPager();
		for(const char *sLine = gsHelp; *sLine; )
		{
			const int iEnd = IndexOf(sLine, '\n');
			Output::PrintText(sLine, (uint)iEnd + 1);
			sLine += iEnd + 1;
		}
		return bFound ? COMMAND_OK : COMMAND_FAILED;
	}
	if(strcmp(sName, "--version") == 0 || strcmp(sName, "version") == 0)
	{
		Output::Print("git version %s (TediOS)\n", TOS_APP_VERSION);
		return COMMAND_OK;
	}
	for(uint uCommand = 0; uCommand < sizeof(gCommands) / sizeof(gCommands[0]); uCommand++)
	{
		if(strcmp(gCommands[uCommand].sName, sName) == 0)
		{
			Arguments Parsed;
			Parsed.Parse(sNext);
			return gCommands[uCommand].pFunction(&Parsed);
		}
	}
	Fail("There is no command %s. \"git help\" lists all.", sName);
	return COMMAND_FAILED;
}

extern "C" int ApplicationMain(void)
{
	if(!IsOutputPiped())
	{
		printf("\n");		//The line with the command has not ended.
	}
	const int iResult = RunCommand();
	Output::SetColor(BLACK);
	if(iResult == COMMAND_FAILED && !Output::Stopped())
	{
		printf("git: %s\n", FailText());
	}
	else if(iResult == COMMAND_FAILED)
	{
		printf("%s\n", FailText());
	}
	Keyboard::KillCommand(false);		//The shell would stop a script otherwise.
	return iResult ? 1 : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

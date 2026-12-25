////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MainForm, see MainForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include <stdio.h>

#include "MainForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MainForm::MainForm(void)
{
	this->iClicks = 0;
	this->SetText("$name$");
	this->SetClientSize(360, 140);

	this->HelloLabel.SetText("Click the button.");
	this->HelloLabel.SetLocation(20, 20);
	this->Add(&this->HelloLabel);

	this->HelloButton.SetText("&Hello");
	this->HelloButton.SetBounds(20, 60, 100, 28);
	this->HelloButton.Click.Add(this, &MainForm::OnHello);
	this->Add(&this->HelloButton);
}

void MainForm::OnHello(Component *pSender)
{
	this->iClicks++;
	char sText[64];
	snprintf(sText, sizeof(sText), "Hello from TediOS! %d", this->iClicks);
	this->HelloLabel.SetText(sText);
	printf("Clicked %d time(s)\n", this->iClicks); //Visual Dev displays this in Debug.
}

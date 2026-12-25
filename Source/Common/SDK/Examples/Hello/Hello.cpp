////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    An application with a window, made in TediOS: a name, a button and an answer. Build.bat compiles it, then "Hello" starts it from the desktop.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include <stdio.h>
#include <string>

#include <TediOS/API.h>
#include <TediOS/Forms/Forms.h>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class HelloForm : public Form {
public:
	HelloForm(void)
	{
		this->SetText("Hello");
		this->SetClientSize(320, 130);

		this->Question.SetText("What is your name?");
		this->Question.SetLocation(20, 20);
		this->Add(&this->Question);

		this->Name.SetBounds(20, 45, 190, 24);
		this->Add(&this->Name);

		this->GreetButton.SetText("&Greet");
		this->GreetButton.SetBounds(220, 45, 80, 24);
		this->GreetButton.Click.Add(this, &HelloForm::OnGreet);
		this->Add(&this->GreetButton);

		this->Answer.SetLocation(20, 90);
		this->Add(&this->Answer);
	}

private:
	void OnGreet(Component *)
	{
		std::string Text = "Hello, ";
		Text += this->Name.Text()[0] ? this->Name.Text() : "world";
		this->Answer.SetText((Text + "!").c_str());
		printf("%s!\n", Text.c_str()); //To the console that it was started from, if there is one.
	}

	Label Question;
	TextBox Name;
	Button GreetButton;
	Label Answer;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int main()
{
	HelloForm Main;
	return Application::Run(&Main);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_H_
#define _FORMS_H_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The Forms library: forms and controls for applications on a desktop, see "Documentation/Forms/Design.md". An application
        that uses it names the directory in its Build.bat, and Imaging, which it draws pictures with:
        BuildApplication.bat "%~dp0" NAME Forms Imaging

        #include "../../../Common/Forms/Forms.h"

        class MainForm : public Form {
        public:
            MainForm(void)
            {
                this->SetText("Hello");
                this->Hello.SetText("Hello, world!");
                this->Hello.SetLocation(20, 20);
                this->Add(&this->Hello);
            }
        private:
            Label Hello;
        };

        extern "C" int ApplicationMain(void)
        {
            MainForm Main;
            return Application::Run(&Main);
        }
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Component.h"
#include "Painter.h"
#include "Control.h"
#include "Form.h"
#include "Application.h"
#include "Timer.h"
#include "Menu.h"
#include "EditMenu.h"
#include "Label.h"
#include "Button.h"
#include "TextBox.h"
#include "TextEditor.h"
#include "TextFile.h"
#include "Highlighter.h"
#include "SyntaxEditor.h"
#include "CheckBox.h"
#include "ProgressBar.h"
#include "ScrollBar.h"
#include "Slider.h"
#include "ListBox.h"
#include "ListView.h"
#include "DataGrid.h"
#include "Splitter.h"
#include "TabStrip.h"
#include "ToolBar.h"
#include "LineChart.h"
#include "ComboBox.h"
#include "TreeView.h"
#include "TreeList.h"
#include "MainMenu.h"
#include "StatusBar.h"
#include "Panel.h"
#include "Picture.h"
#include "ImageBox.h"
#include "ConsoleView.h"
#include "MessageBox.h"
#include "FileDialog.h"
#include "FontDialog.h"
#include "ColorPicker.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif

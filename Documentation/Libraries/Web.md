# Web

`Source/Common/Web` is for applications that make a page of [the web server](../Guide/Applications.md#webserv). Name `Web` in the `Build.bat`.

This one says hello to the name in `http://10.0.0.5/hello?name=Ted`:

```cpp
#include "../../../Common/Application/API.h"
#include "../../../Common/sprintf.H"
#include "../../../Common/Web/WebRequest.h"

extern "C" int ApplicationMain(void)
{
	WebRequest Request;
	if(!Request.Read())
	{
		printf("\nThis makes a page for WEBSERV.\n");	//It was started in another way.
		return 1;
	}

	char sName[64] = "you";
	Request.GetValue("name", sName, sizeof(sName));

	WebText Page;
	Page.Add("Content-Type: text/html; charset=utf-8\n\n");
	Page.Add("<!DOCTYPE html><title>Hello</title><h1>Hello ");
	Page.AddHtml(sName);
	Page.Add("</h1>");
	Console::PutS(Page.Text());
	return 0;
}
```

Add it to `applications` in `AppData\WebServ\Settings.yaml`, and start `webserv` again:

```yaml
applications:
  /hello: Hello
```

## The answer

What the application prints: headers, an empty line, and the page.

| Header | Meaning |
|---|---|
| `Content-Type:` | What it is. HTML, if there are other headers but not this one |
| `Status:` | The status, like `Status: 404`. 200 without it |
| `Location:` | Sends the browser to another address, with status 302 if there is no `Status:` |
| Others | Go to the browser as they are, like `Set-Cookie:`. All together up to about 480 characters |

The first one has to be one of these three. Text that starts with something else has no headers: the browser displays it as plain text. The web server adds
`Content-Length`, and `Cache-Control: no-store` if there is no `Cache-Control`. A page can be 4 MB.

The browser only gets it when the process has exited with exit code 0. After a form was sent with `POST`, answer with `Status: 303` and a `Location:`,
so that loading the page again does not send the form again.

## WebRequest

| Function | What it does |
|---|---|
| `Read()` | Reads the request, first. `false` if the web server did not start this application |
| `Method()` | `GET`, `HEAD` or `POST`. For `HEAD` the web server leaves the page out |
| `Path()` | The address without the query, like `/hello`, as the browser sent it |
| `Query()` | What comes after the `?`, or empty |
| `GetValue(sName, sOut, uSize)` | A field of the form that was sent, or a value of the query, decoded. `false` if there is none |
| `GetHeader(sName, sOut, uSize)` | A header, like `Cookie`. `X-Remote-Address` is the address of the browser |
| `Body()`, `BodyLength()` | What was sent with a `POST`, also when it is not a form |
| `Decode(pText, uLength, sOut, uSize)` | Decodes a part of an address, with `%20` and `+` |

Values that do not fit are cut off. Forms with files (`multipart/form-data`) are only in `Body()`.

## WebText

A text that grows, to build the page.

| Function | What it does |
|---|---|
| `Add(sText)` | Adds HTML as it is |
| `AddHtml(sText)` | Adds text: `<` becomes `&lt;`. **Use it for everything that comes from a visitor** |
| `AddUrl(sText)` | Adds a name in a link: a space becomes `%20` |
| `AddBytes(pBytes, uCount)` | Adds bytes |
| `Text()`, `Length()` | All of it |
| `Failed()` | There was not enough memory for all of it |

`printf()` works for the page too. `Source/Apps/GuestBook` is a larger example, with a form and a file. Two copies of an application can run at the same time, for two
visitors: when one writes a file, the other one can not open it, so try again after a moment.

# The script helper

The helper writes scripts from a description in words. A language model that runs on your own Mac, or on another computer in your home network, does the writing; Maket tells it what a script can do, tries what it writes on a copy of the snippet, and hands an error back to be corrected. A script that ran comes into the editor of the script window. It is not applied: you read it, and Run it.

Without the address of a model server in the preferences there is no helper, and Maket sends nothing anywhere. An address on the internet is refused.

## Setting it up, once

Maket has no model of its own. A free program on the Mac runs one, and Maket talks to it. Three that work this way are Ollama, LM Studio and oMLX.

- With Ollama: install it from ollama.com and start it. In its settings, set the context length to 16000 or more: its own standard can be as low as 4000, which is too short for what Maket tells the model. In Terminal, ollama pull and the name of a model fetches one. The address for Maket is 127.0.0.1:11434.
- With LM Studio: install it from lmstudio.ai, download a model, load it with a context length of 16000 or more, and start its server. The address is 127.0.0.1:1234.
- With oMLX: start it and load a model. The address is 127.0.0.1:8000. If it asks for a key, put the same key in the preference Key.

Then Utilities > Preferences > Script helper > Model server: type the address. The script window has the helper's field from then on.

## Which model

A model takes memory as long as it is loaded, beside Max, conTimbre and Maket. On a Mac with 24 GB, begin with one whose file is 6 to 10 GB. One of 16 GB or more may write better scripts, but leaves little for anything else. A model made for writing code or following instructions, with a few billion parameters or more, is what you look for; a model for images or for embeddings cannot do it.

./build.sh bench 127.0.0.1:11434 and the name of the model puts 24 requests with a known answer to a model and writes how many came out right, and how long it took, into Measurements. So two models can be compared on your own Mac.

## Asking for a script

- Open a snippet, select the notes, open the script window (⌥⌘E).
- Type in the field under the editor what the script should do, and press Return or Write. For example: every third note an octave higher and half as long. The model reads English best.
- The line beside Console tells what the helper is doing. The console says what the script does, what went wrong at a try, and what the script did on the copy, such as 12 notes changed.
- The script is in the editor. Read it, then Try, or Run. Save it when it is worth keeping.
- With nothing selected, ask for new material: Run gives a new snippet.
- Say it exactly. "Softer" leaves the helper to guess; "velocity down by 20" does not. Two short requests, one after the other, do better than a long one.

## Changing a script

With Change this script on, the script in the editor goes with the request, and the helper changes it: the same, but in eighth tones. It goes on by itself when the helper has written something, and off when you choose another script. With it on you can also ask a question about the script; the answer comes in the console.

## What it can get wrong

A script that ran is not always the script you meant. Maket checks that it runs and that it does something; it cannot check that it does what you asked. Try lists every note a run would change, and one undo takes a run back.

- After three tries without a script that runs, the helper stops and shows its last try. Say it differently, or in smaller steps.
- Stop, or ⌘. , ends it at any moment.
- "The server read only a part": the context length of the model server is too short. Set it to 16000 or more.
- The first request after a start is slow: the server loads the model and reads what Maket tells it. The next ones are faster.

## What the model is told

- What Maket's scripts can do: the functions, the Edition commands, four examples.
- The voices of the open snippet and how many notes are selected; and the first 16 of them, unless the preference The helper sees the selected notes is off.
- The functions of your libraries that share words with the request or say nearly the same, up to 18, and up to two scripts that do. The model is asked to use them where they fit. To be certain of one, name it: use nSpGen, or with OMTristan. Your own saved scripts are among those, unless the preference Your saved scripts serve as examples is off.
- Your request, and the script in the editor when it is to be changed.

All of it goes to the address in the preferences and nowhere else.

## Copy for a chat

Beside the line for an expression. It copies what a script can do, the voices of the open snippet and the script in the editor, to paste into any assistant you like, with your request under it. The selected notes are not in it. It works without a model server too.

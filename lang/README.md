# Languages

Every file in this folder is one language of the interface. To add a language, add a file. Nothing else in the project has to change.

1. Copy [en.txt](en.txt) and name the copy with the code of your language: `de.txt`, `fr.txt`, `pt-BR.txt`.
2. Translate the text to the right of each `=`. Keep the key on the left as it is.
3. Look at the result, then send a pull request with the file. GitHub builds the program and checks the texts.

You do not have to translate everything: what is missing is shown in English.

## Rules

- `language` is the name of the language in the language itself, such as `Deutsch`.
- `number` is the number 1234.5 written your way: `1.234,5` or `1 234,5`. The program takes the separators from it.
- `units` and `units_1024` are six units each, from a byte up.
- Names in braces, such as `{size}`, are replaced with values. Keep them all; the order is up to you.
- `\n` starts a new line. A line that begins with `#` is a comment.
- A text without a full stop at the end stays without one.
- Keep it short. A button grows with its text, but a long explanation is cut in a narrow window.
- Save the file in UTF-8. Languages written from right to left are not supported yet.

## How to see your translation

You do not have to build anything. Put the file into the `lang` folder next to the settings and restart DiskEye:

| System | Folder |
|---|---|
| Windows | `%LOCALAPPDATA%\DiskEye\lang` |
| Mac | `~/Library/Application Support/DiskEye/lang` |

Create the folder if it is not there. The language appears in the list at the top of the settings. A file with the code of a built-in language replaces that language.

## Checks

`python live/lang.py` checks all the files, and every build runs it. It stops at an unknown or repeated key, a lost name in braces and a wrong `number` or `units`, and lists the texts that are still in English. After that the tests draw every screen in every language and look for texts that do not fit.

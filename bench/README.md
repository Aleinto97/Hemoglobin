# Next to Chrome

Two scripts that anybody can run. Their first lines say how.

- `browsers.mjs`: how long browsers take to start and to read a website, with how much memory, and how quick their scripts are. Each release is measured with it, in the summary of its workflow run.
- `answers.mjs`: how much an agent reads for a first look at a page and after a click, with `hemo mcp` and with Playwright MCP.

## Finding bugs

Agents test a small web app that they have never seen, some with `hemo mcp` and some with Playwright MCP and Chrome. Ten bugs are hidden in each app. Means of nine testers a side, three for each of three apps, on 26 December 2026:

| | `hemo mcp` | Playwright MCP |
|---|--:|--:|
| Hidden bugs found, of 10 | 9.8 | 9.9 |
| Other real bugs, all nine testers together | 11 | 9 |
| False reports | 0 | 0 |
| Minutes | 17.8 (11.6 to 22.9) | 27.8 (24.1 to 31.4) |
| Calls | 94 | 129 |
| Tokens written for the calls | 19,000 | 39,000 |
| Tokens read as text | 177,000 | 118,000 |
| Pictures looked at, and their tokens, about | 41 (52,000) | 22 (21,000) |

Both find the same. With `hemo` it takes about two thirds of the time, and the agent writes half as much but reads half as much again. Those with Playwright MCP mostly wrote scripts for it, which wait for fixed times, and for 30 seconds when something isn't there: 7 of the 10 minutes between them are time in which the tools worked.

- The apps are a library, a tool for invoices and a planner for meals: React, Vue, and pages without a framework, 1,600 to 1,800 lines each. Three agents wrote them and chose the bugs. Their brief named neither browser. [agent-bugs.tar.gz](https://github.com/G-man3207/Hemoglobin/releases/download/v0.1.1/agent-bugs.tar.gz) has the apps, the lists of their bugs, all briefs, and what connects a tester to a browser, to do the same again.
- Hemoglobin 7281a97a was built before a line of the apps was written and stayed as it was until the last report was in. Nobody who works on it looked at an app or the list of its bugs before that. Playwright MCP 0.0.88 with Chrome 159.0.8154.112 was the newest. Both had their default settings, but for `--headless` and `--no-sandbox`.
- All testers were Claude Opus 5.6 with the same brief and 40 minutes at most, and began at the same time for each app on the same machine. No run was left out. The time is from the first to the last call, with what the agent thinks in between.
- Other agents judged the reports without knowing who had used what, and tried each bug in Chrome that isn't in the key.
- One rule for the judges came late, after some reports: to do in Chrome what a person does, with the mouse and single keys. All three with `hemo` had found that the first choice in a list is lost in one app, and none with Playwright MCP. It is so in Chrome, but `selectOption` hides it, as it sends `input` and `change` from one script. Without this rule those three could have counted as false.
- The bugs were too easy to tell the two apart by what they find, and nine testers a side are few. Another model, or other apps, can give other numbers.
- After the test we read what the nine had been told: 54% of it were lines that the same agent knew already, word for word. Answers say less twice since then. The same calls, sent once more to the build right before that change (76d9f983) and to the one after it (0ab91bad), give 173,000 and 141,000 tokens, 19% less, and all 442 texts and amounts that the reports quote from the answers are still in them. That is a replay and no new test, so the table stays as it was.
- We had done the same before with five apps with which we had improved `hemo` all day. That says nothing about others, so it isn't here.

## What answers cost

Measured on 26 December 2026 with `answers.mjs`: Hemoglobin b2775df6, Playwright MCP 0.0.88 with Chrome 159.0.8154.112, Node 24.22.3, on a rented server in Helsinki (Debian 13, 16 cores).

| Tokens | hemo 0.1.0 | Playwright 1.67.0-alpha-2026-12-17 | HTML | Words of the page: hemo | Playwright |
|---|--:|--:|--:|--:|--:|
| https://en.wikipedia.org/wiki/Coffee (1) | 10,449 | 141,496 | 472,773 | 33% | 100% |
| https://news.ycombinator.com/ | 4,631 | 12,232 | 10,718 | 100% | 100% |
| https://github.com/microsoft/playwright | 9,235 | 20,774 | 184,879 | 99% | 99% |
| https://developer.mozilla.org/en-US/docs/Web/HTML/Reference/Elements/button (1) | 14,319 | 63,595 | 37,865 | 90% | 100% |
| https://www.bbc.com/news | 4,604 | 13,426 | 117,121 | 94% | 100% |
| https://www.theguardian.com/international (1) | 13,971 | 42,194 | 506,733 | 83% | 99% |
| https://www.gov.uk/ | 2,255 | 5,851 | 30,459 | 100% | 100% |
| https://www.python.org/ | 4,203 | 8,609 | 15,298 | 92% | 100% |
| https://react.dev/learn | 4,753 | 11,588 | 93,250 | 97% | 100% |
| https://pypi.org/project/requests/ | 3,874 | 8,666 | 100,607 | 100% | 100% |
| https://www.w3.org/ | 1,738 | 3,547 | 13,798 | 100% | 100% |
| https://www.nasa.gov/ | 2,525 | 6,697 | 131,441 | 100% | 100% |
| https://www.apple.com/ | 3,828 | 10,285 | 141,053 | 88% | 98% |
| https://arxiv.org/abs/1706.03762 | 2,696 | 5,325 | 14,763 | 100% | 100% |
| https://www.booking.com/ | 14,401 | 39,005 | 413,152 | 65% | 100% |
| https://www.openstreetmap.org/ | 686 | 1,901 | 14,969 | 100% | 100% |
| https://www.mozilla.org/en-US/ | 2,807 | 7,022 | 34,674 | 80% | 100% |
| https://www.who.int/ | 3,930 | 6,504 | 259,882 | 100% | 100% |
| https://docs.python.org/3/library/json.html | 9,887 | 26,009 | 34,926 | 95% | 100% |
| https://getbootstrap.com/ | 1,283 | 3,141 | 25,464 | 90% | 100% |
| **All 20 pages** | **116,075** | **437,867** | **2,653,825** | **90%** | **100%** |
| **Without those with (1), 17 pages** | **77,336** | **190,582** | **1,636,454** | **94%** | **100%** |
| Click button "Tools", https://en.wikipedia.org/wiki/Coffee (2) | 509 | 84 + 142,388 | | | |
| Click button "Code", https://github.com/microsoft/playwright | 156 | 720 | | | |
| Click button "Switch color theme", https://developer.mozilla.org/en-US/docs/Web/HTML/Reference/Elements/button | 418 | 397 | | | |
| Click button "Show navigation menu", https://www.gov.uk/ (2) | 500 | 85 + 6,877 | | | |
| Click tab "Release history. Focus will be moved to the release history panel.", https://pypi.org/project/requests/ (2) | 2,444 | 111 + 32,123 | | | |
| Click button "Standards & groups", https://www.w3.org/ | 228 | 747 | | | |
| Click button "Explore", https://www.nasa.gov/ (2) | 428 | 91 + 7,875 | | | |
| Click tab "Code, Data, Media", https://arxiv.org/abs/1706.03762 (2) | 397 | 102 + 5,499 | | | |
| Click button "Health topics", https://www.who.int/ | 158 | 695 | | | |
| Click button "Toggle theme (auto)", https://getbootstrap.com/ | 47 | 313 | | | |
| **All 10 clicks** | **5,285** | **3,345 + 194,762** | | | |
| The tools, once | 703 | 4,722 | | | |

1. hemo stopped after 600 lines or 50,000 bytes, and said so.
2. Playwright MCP left out what changed. The second number is the snapshot that has it.

- The pages are the first 20 of a list of 36, written down before anything was measured, that let both browsers in from this server. Before the 20th, npm, IMDb and DuckDuckGo turned only Chrome away, IKEA turned both away, and Stack Overflow checked both for some seconds, which `hemo` didn't wait for.
- Both have their default settings, but for `--headless`, and `--no-sandbox` for root. Playwright's snapshot is taken three seconds after the page opened. `hemo` answers by itself once a page is at rest, after 5 seconds at most.
- "Words of the page" are the different words that a person can read there in Chrome, and how many of them the answer has. `hemo` leaves some out: what comes after its limit, the end of long names and texts of pictures, and of a list of choices all but the chosen one. `snapshot` with a part of the page shows more of it.
- The numbers are for whoever wants to read the whole page. Playwright MCP also has `browser_find`, and `hemo` takes a part of the page for `snapshot`: both give less.
- Websites change, and some show each visitor something else. Two runs in a row differed by less than one per cent.

# Temporary-space contract

Applies to every Skirmball scratch task, including tests and viewer proposals. The two
generic commands own directories, not business dependencies. Run from the explicit
workspace C:/Users/user/Desktop/Skirmball; reuse the returned id throughout the work.

## Create

~~~powershell
python temporary-tool/create-temporary-space.py --purpose 'Describe the work'
python temporary-tool/create-temporary-space.py --purpose 'Describe the work' --id RETAINED_UUID
~~~

--purpose is nonempty; --id is optional. A supplied UUID is chosen once for safe
retry. Success returns JSON with ok=true, space_id, absolute path and status
created or already_exists. Reusing an id with another purpose, an unowned existing
directory or inconsistent marker is rejected. The command creates only tmp/<id>/
and space.json (id/purpose/creation time/active lifecycle); it opens no review,
copies no assets and starts no server.

## Use

Keep candidate source, test profiles, captures and intermediates inside that space.
Reuse it across correction rounds; do not create another full run per remark.
Multiple activities can share it, so the agent must account for all of them before
deleting the space. Useful unfinished source remains there until admitted, otherwise
secured, or explicitly abandoned. An end of chat turn is not an end of ownership.

Do not use `unity/` for scratch folders, proposal assets or experimental scenes.
They belong to the owned space. Normal explicitly scoped production source changes,
generated imports and editor caches retain their existing locations and contracts.

Each producer may replace only its known disposable area. The asset publisher
owns its superseded builds; it preserves prepared future revisions and other
work. Registration carries the space id, but generic tools have no viewer imports,
callbacks, usage lists, reference counters, dependency graph or unused-file detector.
No clean command, automatic age expiry or background deletion scheduler.

## Windows browser tests

Use the standalone **Chrome Headless Shell** for Windows CDP checks, Playwright
or Puppeteer launches, screenshots and one-off visual reviews. Desktop Chrome
can try an empty Windows password when it initializes a fresh profile. On this
workstation ten failed attempts in ten minutes locked the account. Adding
`--headless=new` to desktop Chrome still runs that password check.
[Chromium issue](https://issues.chromium.org/issues/562403601)

The shared per-user executable is
`%LOCALAPPDATA%\Programs\ChromeForTesting\chrome-headless-shell-win64\chrome-headless-shell.exe`.
To provision another Windows host, extract Google's win64 **chrome-headless-shell**
archive into `%LOCALAPPDATA%\Programs\ChromeForTesting`, keeping its top-level
directory. The verified build is 158.0.8127.88. Its ZIP SHA-256 is
`E935EA2D4633495B5E9AB7BC66BCD982806329C0EE9ECBAFC1AC9596A3B34CDB`.
[Official download](https://storage.googleapis.com/chrome-for-testing-public/158.0.8127.88/win64/chrome-headless-shell-win64.zip)

For the Production Board, run the following from the Skirmball root using the ID of
your active space. The start command prints the loopback CDP port. Stop the
owned browser after the check.

~~~powershell
python assets-bank/tests/viewer/browser.py start --space-id $spaceId
python assets-bank/tests/viewer/browser.py stop --space-id $spaceId
~~~

For a standalone check, pass the shell executable directly to the process
launcher (or as the automation library's `executablePath`). Put each private
profile inside the owned space. If the shell is missing, install it before
running the test. Keep desktop Chrome, Edge and personal profiles out of the
fallback path. The shared Codex Mobile `TestBrowser.mjs` also selects the shell.

After changing the runner or browser version, launch it with three fresh
profiles, navigate and capture a frame in each, then close each process. Compare
the account's read-only failure counter immediately before and after the batch.
On an otherwise idle workstation it should stay the same.

~~~powershell
([ADSI]("WinNT://" + $env:COMPUTERNAME + "/" + $env:USERNAME + ",user")).psbase.InvokeGet("BadPasswordAttempts")
~~~

## Delete

~~~powershell
python temporary-tool/delete-temporary-space.py --id RETAINED_UUID
~~~

Before calling: secure useful source, finish other uses and close only owned
processes/handles. Never stop the shared viewer/CMT or unrelated applications.
The tool derives its path from the id; it accepts no arbitrary deletion path.

It verifies the UUID, matching marker, resolved containment in this project's tmp/
and reparse/junction safety. It marks the space deleting, removes owned contents
without interpreting their value, keeps the marker through partial failure, then
confirms absence. Child links are not followed into another tree.

Confirmed success returns ok=true, space_id, absolute path, status deleted and
removed_bytes; an already absent valid id returns already_absent. removed_bytes is
measured logical file size, not physical disk blocks. A lock/interruption/permission
failure returns ok=false, a stable error code/message and relevant remaining paths;
inspect it, close the owned blocker and retry the same id. Never report partial
deletion as complete. JSON goes to stdout, diagnostics to stderr, success exit 0.

## Boundaries and handoff

Persistent user notes/attachments live in local/viewer/, outside tmp/builds.
Space deletion never removes unresolved feedback. The viewer reconciles missing
or deleting spaces on reads/startup, including deletion while offline. See
[viewer publication](../assets-bank/viewer/README.md#ownership-and-publication).

Archive/original reserve, authored production/Unity source, shared services and
persistent viewer data are outside this ownership. Legacy .tmp/external experiments
are not automatically owned; only an explicit verified transition can retire them.
If useful work remains, report id/path/purpose/next step in HANDOFF.md. Otherwise
delete and report actual success/failure. Do not retain snapshots as task history.

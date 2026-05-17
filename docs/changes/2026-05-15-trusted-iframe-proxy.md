# 2026-05-15 Trusted Iframe Proxy Fix

## Background

Clicking a MapleStory news item inside the embedded page changed the main content iframe to the remote news URL, but the content area became black.

## Root Cause

CEF logs showed the browser blocking the iframe navigation:

```text
Refused to display 'https://mxd.web.sdo.com/' in a frame because it set 'X-Frame-Options' to 'sameorigin'.
```

The affected news page also returns:

```text
X-Frame-Options: SAMEORIGIN
```

So the previous iframe navigation code did route the click into the embedded frame, but Chromium refused to render the remote document because of the response header.

## Changes

- Added a native CEF request/resource handler path in `src/NovaGameBox/cef/CefClientImpl.*`.
- Only trusted MapleStory document navigations are proxied:
  - `mxd.web.sdo.com`
  - `mxdact.web.sdo.com`
- Only main-frame and sub-frame document navigations are handled; normal scripts, images, CSS, and unrelated websites still use CEF's default loader.
- The proxy fetches the remote HTML document with WinHTTP and serves it back to CEF without the blocking `X-Frame-Options` header.
- Added `winhttp.lib` to `src/NovaGameBox/NovaGameBox.vcxproj`.
- Added a regression contract test to ensure the fix stays scoped to trusted MapleStory documents and does not disable global web security.

## Verification

Commands run:

```powershell
npm test
```

```powershell
MSBuild.exe NovaGameBox.sln /t:NovaGameBox /p:Configuration=Debug /p:Platform=Win32 /v:minimal /nologo
```

Results:

- Frontend/native contract tests passed.
- `NovaGameBox.exe` built successfully.

Remaining warning:

- `MSB8028` from the generated CEF wrapper project about shared intermediate directories. This warning existed before and does not block the Debug build.

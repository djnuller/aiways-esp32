"""Exercise the local page in Chromium against a simulated board, without network access."""

import os
from pathlib import Path

from playwright.sync_api import expect, sync_playwright

state = {
    "stage": "usb",
    "failed": 0,
    "signal": -1,
    "clients": 1,
    "boot": 1,
    "version": "1.0.4",
    "apn": "@auto",
    "usb": "test.example",
    "writable": 1,
    "restart": 0,
}
origin = "http://192.168.4.1"
requests, errors = [], []
connected = True
pressed = False


def respond(route):
    req = route.request
    if req.url == origin + "/":
        return route.fulfill(path="main/status.html", content_type="text/html")
    if req.url == origin + "/status":
        if not connected:
            return route.abort()
        return route.fulfill(json=state)
    if req.url == origin + "/apn":
        requests.append(
            (
                req.method,
                req.headers.get("origin"),
                req.headers.get("x-aiways"),
                req.post_data,
            )
        )
        return route.fulfill(
            status=200 if pressed else 403, body="saved" if pressed else "Hold BOOT"
        )
    errors.append(req.url)
    route.abort()


with sync_playwright() as pw:
    browser = pw.chromium.launch(executable_path=os.getenv("CHROME"))
    page = browser.new_page(viewport={"width": 390, "height": 844})
    page.route("**/*", respond)
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.goto(origin)
    expect(page.locator("#badge")).to_have_text("Wi-Fi only")
    for width in [320, 375, 390, 768, 1440]:
        page.set_viewport_size({"width": width, "height": 850})
        assert page.evaluate("document.documentElement.scrollWidth") == width
    expect(page.locator("#apn")).to_have_value("@auto")
    state.update(checked=1, network="238-06", stage="apn")
    expect(page.locator("#current")).to_contain_text("No match")
    expect(page.locator("#unmatched")).to_be_visible()
    state.update(carrier="Flexii")
    expect(page.locator("#brand")).to_have_text("Flexii")
    expect(page.locator("#current")).to_contain_text("No APN on file")
    expect(page.locator("#unmatched")).to_be_visible()
    page.select_option("#carrier", label="YouSee · internet")
    expect(page.locator("#apn")).to_have_value("internet")
    page.select_option("#carrier", value="bredband.oister.dk")
    field = page.locator("#apn")
    expect(field).to_have_value("bredband.oister.dk")
    page.fill("#apn", "private.example")
    state.update(stage="checking", attempt=1, total=7, source="Modem")
    expect(page.locator("#title")).to_have_text("Checking internet access")
    expect(page.locator("#progress")).to_contain_text("APN 1 of 7")
    state.update(stage="switching", attempt=2, source="Fallback", selected="internet")
    expect(page.locator("#title")).to_have_text("Trying another APN")
    state.update(stage="exhausted", failed=1)
    expect(page.locator("#title")).to_have_text("No working APN found")
    expect(page.locator("#badge")).to_have_text("Stopped")
    expect(field).to_have_value("private.example")
    state.update(
        stage="online",
        failed=0,
        signal=19,
        verified=1,
        saved=1,
        source="Saved",
        attempt=1,
        total=6,
        carrier="OiSTER",
        selected="bredband.oister.dk",
    )
    expect(page.locator("#badge")).to_have_text("✓ Ready")
    expect(page.locator("#unmatched")).to_be_hidden()
    expect(page.locator("#brand")).to_have_text("OiSTER")
    expect(page.locator("#plmn")).to_have_text("238-06")
    expect(page.locator("#current")).to_have_text("Automatic · bredband.oister.dk")
    expect(page.locator("#search")).to_contain_text("Verified · saved for this SIM")
    assert page.locator(".track .ok").count() == 7
    if os.getenv("SCREENSHOTS"):
        page.set_viewport_size({"width": 390, "height": 844})
        page.screenshot(path=str(Path(".build/status.png")), full_page=True)
    connected = False
    expect(page.locator("#badge")).to_have_text("Disconnected")
    expect(page.locator("#save")).to_be_disabled()
    connected = True
    expect(page.locator("#save")).to_be_enabled()
    field.fill("wrong/apn")
    page.click("#save")
    assert not requests
    field.fill("private.example")
    page.click("#save")
    expect(page.locator("#reply")).to_contain_text("Hold BOOT")
    pressed = True
    page.click("#save")
    expect(page.locator("#reply")).to_contain_text("Release BOOT")
    assert requests == [("POST", origin, "save", "private.example")] * 2
    state.update(boot=2, apn="private.example", stage="usb")
    expect(page.locator("#reply")).to_contain_text("Board reconnected")
    expect(page.locator("#current")).to_have_text("private.example")
    assert not errors, errors
    assert not page.context.cookies()
    assert page.evaluate("!localStorage.length && !sessionStorage.length")
    browser.close()
    print("Local status, progress, disconnection and APN editor passed.")

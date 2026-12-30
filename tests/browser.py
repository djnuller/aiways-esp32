"""Run after npm run build with Playwright for Python and Chromium installed."""
from pathlib import Path
import os
import sys
from tempfile import TemporaryDirectory
from playwright.sync_api import sync_playwright

url = sys.argv[1] if len(sys.argv)>1 else Path('dist/index.html').resolve().as_uri()
with TemporaryDirectory() as tmp, sync_playwright() as pw:
    browser = pw.chromium.launch(executable_path=os.getenv('CHROME'))
    page = browser.new_page(viewport={'width':1380, 'height':1000})
    requests, errors = [], []
    page.on('pageerror', lambda e: errors.append(str(e)))
    page.on('request', lambda r: requests.append(r.url))
    page.goto(url)
    assert page.locator('#count').inner_text() == '9 / 32 bytes'
    pins = page.locator('[data-pin]')

    def switches():
        return pins.evaluate_all('els => els.map(el=>Number(el.getAttribute("aria-checked")==="true")).join("")')

    assert switches() == "0010"
    page.click('#usbSetup')
    assert switches() == "0110"
    page.click('#hotspot')
    assert switches() == "0010"
    for pos in range(16):
        bits = format(pos, "04b")
        for i, state in enumerate(switches()):
            if bits[i] != state:
                pins.nth(i).click()
        assert switches() == bits
        assert bool(page.locator('#dipStatus.warning').count()) == (bits not in ["0010", "0110"])
    page.click('#hotspot')
    page.click('#random')
    assert len(page.input_value('#password')) == 18
    page.click('#more summary')
    with page.expect_download() as download:
        page.click('#save')
    local = Path(tmp) / 'config.txt'
    download.value.save_as(local)
    page.fill('#password','')
    page.set_input_files('#file', local)
    page.get_by_text('Settings loaded locally.', exact=False).wait_for(timeout=3000)
    assert len(page.input_value('#password')) == 18
    with page.expect_download() as download:
        page.click('#bin')
    assert Path(download.value.path()).read_bytes() == Path('firmware/firmware.bin').read_bytes()
    page.click('#update')
    assert page.locator('#action').inner_text() == 'Apply settings'
    page.fill('#password','short')
    page.click('#go')
    assert 'ASCII' in page.inner_text('#msg')
    page.set_viewport_size({'width':375, 'height':810})
    assert page.evaluate('document.documentElement.scrollWidth') == 375
    assert requests == [url], requests
    assert not errors, errors
    assert not page.context.cookies()
    browser.close()
    print('Browser checks passed. Only the installer document was requested.')

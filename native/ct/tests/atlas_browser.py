"""Smoke-test an offline HTML atlas with Playwright and local Chromium."""
from pathlib import Path
import shutil
import sys
from playwright.sync_api import sync_playwright


def exercise(page, width):
    page.set_viewport_size(dict(width=width, height=880))
    page.locator('#now').click()
    kitchen = page.locator('[data-key="M001"]')
    kitchen.locator('summary').click()
    box = kitchen.locator('.viewer')
    box.locator('input').wait_for()
    assert box.locator('.current').evaluate('async el => {await el.decode();return el.naturalWidth}') in (480,800)
    box.locator('input').press('Home')
    assert box.locator('.left').is_hidden()
    box.locator('input').press('End')
    assert box.locator('.right').is_hidden()
    box.get_by_text('Split',exact=True).click()
    assert box.locator('input').input_value() == '50'
    if box.get_by_text('Previous',exact=True).count():
        box.get_by_text('Previous',exact=True).click()
        assert 'changed pixels' in box.locator('.legend').inner_text()
    for tool, text in [('Walls','Solid cap'),('Height','Support'),('Layers','BG1'),('Objects','live bounds')]:
        box.get_by_text(tool,exact=True).click()
        box.locator('.legend',has_text=text).wait_for()
        assert box.locator('canvas').evaluate('el=>el.getContext("2d").getImageData(0,0,256,224).data.some(x=>x)')
    box.get_by_text('Enlarge',exact=True).click()
    page.locator('dialog[open] canvas').wait_for()
    page.locator('dialog[open]').get_by_text('Close',exact=True).click()
    if box.locator('select').count():
        box.locator('select').select_option(index=0)
        box.locator('input').wait_for()
    assert page.evaluate('document.documentElement.scrollWidth') == width
    page.locator('#items').click()
    page.locator('#search').fill('chair')
    page.locator('summary').first.click()
    assert page.locator('.fit img').first.evaluate('async el=>{el.loading="eager";await el.decode();return el.naturalWidth}') > 0
    page.locator('[data-action="scene"]').first.click()
    page.locator('.inside').first.wait_for()
    assert page.evaluate('document.documentElement.scrollWidth') == width
    page.locator('#all').click()
    page.locator('#options').click()
    page.locator('#coverage').select_option('maps')
    page.locator('summary').first.click()
    page.locator('.source img').wait_for()
    page.locator('#coverage').select_option('pairs')
    assert page.locator('summary').count() > 0
    page.locator('#clear').click()
    page.locator('#search').fill('108')
    page.locator('summary').first.click()
    page.locator('.inside').first.wait_for()
    if page.locator('.inside .viewer').count():
        assert 'Original view only' in page.locator('.inside').first.inner_text()
    assert page.evaluate('document.documentElement.scrollWidth') == width
    if page.locator('#wprogress').count():
        page.locator('#wprogress').click()
        assert page.locator('.wGauge').count() == 7
        assert page.locator('#wPre').inner_text() == 'Before the First Time Jump'
        page.locator('#wPre').click()
        assert 'of 31 maps' in page.locator('#wSampled').inner_text()
        page.locator('#wAll').click()
        assert 'of 504 maps' in page.locator('#wSampled').inner_text()
        assert page.evaluate('document.documentElement.scrollWidth') == width
        page.locator('#wGaps summary').click()
        assert page.locator('#wGaps [data-action=family]').count()
        assert page.evaluate('document.documentElement.scrollWidth') == width
        page.locator('#wGaps [data-action=unknown]').click()
        assert page.locator('#wFilter').input_value() == 'unmatched'
        assert 'lead' in page.locator('#wList small').first.inner_text()
        page.locator('#wprogress').click()
        page.locator('#wPre').click()
        page.locator('#wGaps summary').click()
        assert not page.locator('#wPanel [data-action=unknown]').count()
        page.locator('#wGaps [data-action=tiles]').click()
        assert page.locator('#wFilter').input_value() == 'suggested'
        assert page.locator('[data-tile]').count()
        page.locator('#wprogress').click()
        page.locator('#wPanel [data-action=known]').click()
        assert page.locator('#wFilter').input_value() == 'known'
        page.locator('#wQuery').fill('brown pot')
        page.locator('[data-tile]').click()
        assert page.locator('#wSheet .wSamples img').count() == 12
        assert page.locator('#wSheet .wSamples img').first.evaluate('async el=>{await el.decode();return el.naturalWidth}') == 80
        page.locator('#wSheet .wSamples button').last.click()
        assert page.locator('#wField').input_value() == 'M439'
        assert 'on market stall' in page.locator('.fit[data-spot="192,272"]').inner_text()
        assert page.evaluate('document.documentElement.scrollWidth') == width
        page.locator('#wPanel [data-action=scene]').first.click()
        page.locator('details[open] [data-action=tiles]').click()
        assert page.locator('#wArea').input_value() == 'M439'
        page.locator('#wFilter').select_option(value='unknown')
        assert page.locator('[data-tile]').count() == 0
        assert 'No patterns' in page.locator('#wCount').inner_text()
        page.locator('#wScope').select_option(value='All')
        assert page.locator('#wMore').is_visible()
        assert page.evaluate('document.documentElement.scrollWidth') == width
    print(width, 'px OK')


if __name__ == '__main__':
    with sync_playwright() as pw:
        browser = pw.chromium.launch(executable_path=shutil.which('chromium'))
        page = browser.new_page(has_touch=True, is_mobile=True)
        errors = []
        page.on('pageerror', lambda e: errors.append(str(e)))
        page.set_default_timeout(10000)
        page.set_content(Path(sys.argv[1]).read_text(encoding='utf-8'),wait_until='domcontentloaded',timeout=90000)
        for width in (360,390,1024):
            exercise(page, width)
        assert not errors, errors
        browser.close()

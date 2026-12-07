import {reviewButton,bindReviewAction} from './ReviewIcons.js';
// A bounded collection uses explicit pages rather than clipping or scrolling rows.
export class PagedList {
    constructor(host, rowHeight, emptyText) {
        this.host = host;
        this.rowHeight = rowHeight;
        this.emptyText = emptyText;
        this.items = [];
        this.page = 0;
        host.innerHTML = '<div class="paged-rows"></div><div class="paged-navigation">' +
            reviewButton('left', 'Page précédente') + '<span></span>' + reviewButton('right', 'Page suivante') + '</div>';
        this.rows = host.querySelector('.paged-rows');
        const buttons = host.querySelectorAll('.paged-navigation button');
        this.previous = buttons[0];
        this.next = buttons[1];
        bindReviewAction(this.previous, () => { this.anchor = null; this.page--; this.draw(); });
        bindReviewAction(this.next, () => { this.anchor = null; this.page++; this.draw(); });
        this.resize = new ResizeObserver(() => this.draw());
        this.resize.observe(this.rows);
    }

    set(items, render, reset = false) {
        this.items = items;
        this.render = render;
        if (reset) { this.page = 0; this.anchor = null; }
        this.draw();
    }

    reveal(index) {
        if (index < 0 || index >= this.items.length) return;
        this.anchor = index;
        this.draw();
    }

    draw() {
        if (this.disposed || !this.render || !this.rows.clientHeight) return;
        const active = this.rows.contains(document.activeElement) ? document.activeElement.dataset.focusKey : null;
        const height = this.rowHeight();
        const capacity = Math.max(1, Math.floor(this.rows.clientHeight / height));
        const pages = Math.max(1, Math.ceil(this.items.length / capacity));
        if (this.anchor !== undefined && this.anchor !== null) this.page = Math.floor(this.anchor / capacity);
        this.page = Math.max(0, Math.min(pages - 1, this.page));
        const start = this.page * capacity;
        this.rows.replaceChildren();
        for (const item of this.items.slice(start, start + capacity)) this.rows.append(this.render(item));
        if (!this.items.length) {
            const empty = document.createElement('p');
            empty.className = 'inspector-empty';
            empty.textContent = this.emptyText;
            this.rows.append(empty);
        }
        this.previous.disabled = this.page === 0;
        this.next.disabled = this.page === pages - 1;
        this.host.querySelector('.paged-navigation span').textContent =
            (this.items.length ? start + 1 : 0) + '–' + Math.min(start + capacity, this.items.length) + ' / ' + this.items.length;
        if (active) this.rows.querySelector('[data-focus-key="' + CSS.escape(active) + '"]')?.focus({preventScroll: true});
    }

    dispose() {
        this.disposed = true;
        this.resize.disconnect();
    }
}

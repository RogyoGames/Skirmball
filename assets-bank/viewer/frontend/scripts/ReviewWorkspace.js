import {reviewIcon,reviewButton,bindReviewAction} from './ReviewIcons.js';
import {ViewerNavigation} from './ViewerNavigation.js';
// One review workspace owns pane layout, paging and explicit rendering visibility.
export class ReviewWorkspace {
    constructor(page, back) {
        this.page = page;
        this.host = page.host;
        this.ratio = 50;
        this.rowRatio = 50;
        this.nextNumber = 1;
        this.host.classList.add('review-workspace');
        this.host.innerHTML = '<div class="workspace-bar application-bar">' + reviewButton('back', 'Retour à la banque', 'back') +
            ViewerNavigation.markup('sprites') + '<button class="add-view" aria-label="Ajouter une vue">' + reviewIcon('plus') +
            '<span>Ajouter une vue</span></button>' + reviewButton('link', 'Lier le cadrage', 'linked') +
            '<nav class="view-navigation" aria-label="Vues">' + reviewButton('left', 'Vue précédente', 'previous-view') +
            '<span class="view-counter"></span>' + reviewButton('right', 'Vue suivante', 'next-view') + '</nav></div><div class="views"></div>';
        ViewerNavigation.bind(page.app, this.host);
        this.grid = this.host.querySelector('.views');
        this.divider = this.createDivider('columns', 'Répartir la largeur entre les vues', 'vertical');
        this.rowDivider = this.createDivider('rows', 'Répartir la hauteur entre les vues', 'horizontal');
        this.junction = this.createDivider('junction', 'Répartir la largeur et la hauteur des vues');
        this.empty = document.createElement('p');
        this.empty.className = 'workspace-empty';
        this.empty.textContent = 'Aucun sprite disponible.';
        this.grid.append(this.empty);
        const button = this.host.querySelector('.back');
        button.hidden = !back;
        bindReviewAction(button, () => { if (!page.busy()) back?.(); });
        bindReviewAction(this.host.querySelector('.add-view'), () => {
            if ((!page.busy() || page.canBrowse()) && page.active) page.add(page.active.entry?.key, page.active);
        });
        const linked = this.host.querySelector('.linked');
        linked.setAttribute('aria-pressed', String(page.linked));
        bindReviewAction(linked, () => {
            if (page.busy()) return;
            page.linked = !page.linked;
            linked.setAttribute('aria-pressed', String(page.linked));
            if (page.linked && page.active) page.cameraChanged(page.active);
        });
        bindReviewAction(this.host.querySelector('.previous-view'), () => this.cycle(-1));
        bindReviewAction(this.host.querySelector('.next-view'), () => this.cycle(1));
        this.onResize = () => this.layout();
        window.addEventListener('resize', this.onResize);
        window.visualViewport?.addEventListener('resize', this.onResize);
        this.resize = new ResizeObserver(this.onResize);
        this.resize.observe(this.grid);
    }

    register(cell) {
        cell.number = this.nextNumber++;
        cell.root.querySelector('.view-number').textContent = 'Vue ' + cell.number;
    }

    cycle(delta) {
        if ((this.page.busy() && !this.page.canBrowse()) || !this.page.cells.length) return;
        const cells = this.page.cells;
        const index = cells.indexOf(this.page.active);
        const cell = cells[(index + delta + cells.length) % cells.length];
        if (this.focused) this.focused = cell;
        this.page.activate(cell);
    }

    focus(cell) {
        if (this.page.busy() && !this.page.canBrowse()) return;
        this.focused = this.focused === cell ? null : cell;
        this.page.activate(cell);
        this.layout();
    }

    createDivider(axis, label, orientation) {
        const divider = document.createElement('div');
        divider.className = 'workspace-divider divider-' + axis;
        divider.tabIndex = 0;
        divider.setAttribute('role', orientation ? 'separator' : 'button');
        divider.setAttribute('aria-label', label);
        divider.title = label + ' · Double-clic pour rééquilibrer';
        if (orientation) divider.setAttribute('aria-orientation', orientation);
        this.grid.append(divider);
        divider.onpointerdown = event => {
            if (event.button !== 0) return;
            event.preventDefault();
            divider.focus({preventScroll: true});
            divider.setPointerCapture(event.pointerId);
            this.grid.classList.add('resizing');
        };
        divider.onpointermove = event => {
            if (!divider.hasPointerCapture(event.pointerId)) return;
            const bounds = this.grid.getBoundingClientRect();
            if (axis !== 'rows') this.ratio = this.clampRatio((event.clientX - bounds.left) / bounds.width * 100, bounds.width, 500);
            if (axis !== 'columns') this.rowRatio = this.clampRatio((event.clientY - bounds.top) / bounds.height * 100, bounds.height, 320);
            this.layout();
        };
        divider.onpointerup = event => {
            if (divider.hasPointerCapture(event.pointerId)) divider.releasePointerCapture(event.pointerId);
        };
        divider.onlostpointercapture = () => this.grid.classList.remove('resizing');
        const reset = () => {
            if (axis !== 'rows') this.ratio = 50;
            if (axis !== 'columns') this.rowRatio = 50;
            this.layout();
        };
        divider.ondblclick = reset;
        divider.onkeydown = event => {
            if (event.key === 'Home' || (axis === 'junction' && ['Enter', ' '].includes(event.key))) {
                event.preventDefault();
                reset();
                return;
            }
            const horizontal = ['ArrowLeft', 'ArrowRight'].includes(event.key);
            const vertical = ['ArrowUp', 'ArrowDown'].includes(event.key);
            if (!(horizontal && axis !== 'rows') && !(vertical && axis !== 'columns')) return;
            event.preventDefault();
            const step = event.shiftKey ? 5 : 1;
            if (horizontal) this.ratio = this.clampRatio(this.columnRatio + (event.key === 'ArrowLeft' ? -step : step), this.grid.clientWidth, 500);
            if (vertical) this.rowRatio = this.clampRatio(this.heightRatio + (event.key === 'ArrowUp' ? -step : step), this.grid.clientHeight, 320);
            this.layout();
        };
        return divider;
    }

    clampRatio(ratio, size, minimum) {
        const limit = Math.min(50, minimum / Math.max(1, size - 1) * 100);
        return Math.max(limit, Math.min(100 - limit, ratio));
    }

    updateDivider(divider, visible, value, size, minimum) {
        divider.hidden = !visible;
        if (!visible) return;
        divider.setAttribute('aria-valuemin', this.clampRatio(0, size, minimum).toFixed(1));
        divider.setAttribute('aria-valuemax', this.clampRatio(100, size, minimum).toFixed(1));
        divider.setAttribute('aria-valuenow', value.toFixed(1));
    }

    layout() {
        if (this.disposed || this.page.suspended) return;
        const page = this.page;
        this.empty.hidden = page.cells.length > 0;
        const height = Math.min(innerHeight, window.visualViewport?.height || innerHeight);
        this.host.style.setProperty('--workspace-height', height + 'px');
        const capacity = this.grid.clientWidth < 1180 ? 1 : height < 780 ? 2 : 4;
        const index = Math.max(0, page.cells.indexOf(page.active));
        const start = Math.floor(index / capacity) * capacity;
        if (this.focused && !page.cells.includes(this.focused)) this.focused = null;
        const shown = this.focused ? [this.focused] : page.cells.slice(start, start + capacity);
        const columns = shown.length > 1 ? 2 : 1;
        const rows = shown.length > 2 ? 2 : 1;
        this.columnRatio = this.clampRatio(this.ratio, this.grid.clientWidth, 500);
        this.heightRatio = this.clampRatio(this.rowRatio, this.grid.clientHeight, 320);
        this.grid.style.gridTemplateColumns = columns === 2 ? 'minmax(0,' + this.columnRatio + 'fr) minmax(0,' + (100 - this.columnRatio) + 'fr)' : 'minmax(0,1fr)';
        this.grid.style.gridTemplateRows = rows === 2 ? 'minmax(0,' + this.heightRatio + 'fr) minmax(0,' + (100 - this.heightRatio) + 'fr)' : 'minmax(0,1fr)';
        for (const cell of page.cells) {
            const visible = shown.includes(cell);
            cell.root.style.gridColumn = shown.length === 3 && cell === shown[2] ? '1 / -1' : '';
            cell.root.hidden = !visible;
            cell.setWorkspaceVisible(visible);
            cell.root.classList.toggle('active', page.active === cell);
            const remove = cell.root.querySelector('.remove-view');
            remove.disabled = page.cells.length === 1 || page.busy();
            remove.title = page.busy() ? 'Finalisez ou annulez la remarque.' : page.cells.length === 1 ? 'Conserver au moins une vue' : 'Supprimer cette vue';
            cell.root.querySelector('.focus-view').setAttribute('aria-pressed', String(this.focused === cell));
        }
        this.updateDivider(this.divider, columns === 2, this.columnRatio, this.grid.clientWidth, 500);
        this.updateDivider(this.rowDivider, rows === 2, this.heightRatio, this.grid.clientHeight, 320);
        this.divider.style.left = this.columnRatio + '%';
        this.divider.style.height = shown.length === 3 ? this.heightRatio + '%' : '100%';
        this.rowDivider.style.top = this.heightRatio + '%';
        this.junction.hidden = rows === 1;
        this.junction.style.left = this.columnRatio + '%';
        this.junction.style.top = this.heightRatio + '%';
        this.host.querySelector('.view-counter').textContent = page.cells.length ? (index + 1) + ' / ' + page.cells.length : '0 / 0';
        this.host.querySelector('.view-navigation').hidden = page.cells.length < 2;
        for (const selector of ['.add-view', '.linked', '.back', '.previous-view', '.next-view']) {
            const button = this.host.querySelector(selector);
            const navigation = ['.previous-view', '.next-view'].includes(selector);
            const drafting = navigation || selector === '.add-view';
            button.disabled = (page.busy() && !(drafting && page.canBrowse())) || (navigation && page.cells.length < 2);
            if (navigation || selector === '.linked') button.hidden = page.cells.length < 2;
        }
    }

    dispose() {
        this.disposed = true;
        this.resize.disconnect();
        window.removeEventListener('resize', this.onResize);
        window.visualViewport?.removeEventListener('resize', this.onResize);
        this.host.classList.remove('review-workspace');
    }
}

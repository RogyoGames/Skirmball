import {reviewIcon,reviewButton,bindReviewAction} from './ReviewIcons.js';
import {ReviewChoiceSteps} from './ReviewChoiceSteps.js';
import {AssetBrowseFilters} from './AssetBrowseFilters.js';
import {AssetOrganisation} from './AssetOrganisation.js';
import {PagedList} from './PagedList.js';
// A searchable select owns its trigger, adjacent choices and bounded result popup.
export class ReviewSearchSelect {
    constructor(owner, host, label, values, current, change, heading, entries = []) {
        this.owner = owner;
        this.label = label;
        this.values = values;
        this.current = current;
        this.change = change;
        this.heading = heading;
        this.entries = entries;
        this.row = document.createElement('div');
        this.row.className = 'header-choice header-search';
        this.row.innerHTML = '<div class="asset-field"><button class="choose-asset appearance-trigger" type="button"><span></span></button></div>';
        this.button = this.row.querySelector('button');
        this.button.setAttribute('aria-label', label);
        this.button.setAttribute('aria-haspopup', 'dialog');
        this.button.setAttribute('aria-expanded', 'false');
        const selected = values.find(([value]) => value === current);
        this.button.querySelector('span').textContent = selected?.[1] || current;
        this.button.title = label + ' : ' + (selected?.[1] || current);
        this.button.insertAdjacentHTML('beforeend', reviewIcon('down'));
        this.steps = new ReviewChoiceSteps(this.row.querySelector('.asset-field'), this.button, label, values, current, index => this.commit(index, false));
        host.append(this.row);
        this.menu = document.createElement('div');
        this.menu.className = 'selectors source-menu';
        this.menu.id = 'search-choice-' + crypto.randomUUID();
        this.menu.setAttribute('role', 'dialog');
        this.menu.setAttribute('aria-label', 'Choisir : ' + label);
        this.menu.hidden = true;
        this.button.setAttribute('aria-controls', this.menu.id);
        owner.cell.page.host.append(this.menu);
        owner.resize.observe(this.menu);
        bindReviewAction(this.button, () => this.menu.hidden ? this.open() : this.close(true));
        this.keydown = event => {
            if (event.key !== 'Escape' || this.menu.hidden) return;
            event.preventDefault();
            event.stopPropagation();
            this.close(true);
        };
        this.button.addEventListener('keydown', this.keydown);
        this.menu.addEventListener('keydown', this.keydown);
        this.menu.addEventListener('focusout', event => {
            if (event.relatedTarget && !this.menu.contains(event.relatedTarget) && event.relatedTarget !== this.button) this.close();
        });
    }

    open() {
        if (this.button.disabled || !this.owner.openChoice(this)) return;
        this.list?.dispose();
        this.menu.innerHTML = '<div class="source-heading"><strong></strong>' + reviewButton('close', 'Fermer le choix', 'source-close') + '</div>' +
            '<input class="asset-search" type="search" autocomplete="off"><div class="asset-results"></div>';
        this.menu.querySelector('strong').textContent = this.heading;
        bindReviewAction(this.menu.querySelector('.source-close'), () => this.close(true));
        if (this.entries.length) {
            const host = document.createElement('div');
            this.menu.querySelector('.asset-results').before(host);
            this.filters = new AssetBrowseFilters(this.owner.cell.app, host, () => { this.filter(this.menu.querySelector('input').value); this.owner.positionPanel(this.menu, this.button); });
            this.filters.render(this.entries);
        }
        const search = this.menu.querySelector('input');
        search.setAttribute('aria-label', 'Rechercher : ' + this.label);
        search.placeholder = 'Rechercher : ' + this.label;
        this.list = new PagedList(this.menu.querySelector('.asset-results'), () => innerWidth <= 600 ? 42 : 34, 'Aucun asset trouvé.');
        search.oninput = () => this.filter(search.value);
        this.menu.hidden = false;
        this.button.setAttribute('aria-expanded', 'true');
        this.owner.positionPanel(this.menu, this.button);
        this.filter('');
        this.list.reveal(this.values.findIndex(([value]) => value === this.current));
        search.focus({preventScroll: true});
    }

    filter(query) {
        const normalize = AssetOrganisation.normalize;
        query = normalize(query.trim());
        const matches = this.filters ? new Set(this.filters.filter(this.entries, query).map(entry => entry.id)) : null;
        const rows = this.values.map(([value, label, hint], index) => ({value, label, hint, index}))
            .filter(row => matches ? matches.has(row.value) : normalize(row.label + ' ' + row.value).includes(query));
        this.list.set(rows, row => {
            const button = document.createElement('button');
            button.className = 'asset-option';
            button.dataset.value = button.dataset.focusKey = row.value;
            button.setAttribute('aria-pressed', String(row.value === this.current));
            button.textContent = button.title = row.label;
            if (row.hint) {
                const hint = document.createElement('small');
                hint.textContent = row.hint;
                button.append(hint);
            }
            bindReviewAction(button, () => this.commit(row.index));
            return button;
        }, true);
    }

    commit(index, focus = true) {
        if (this.button.disabled || this.owner.cell.page.busy()) return;
        const value = this.values[index][0];
        this.close(focus);
        if (value !== this.current) this.change(value);
    }

    close(focus = false) {
        this.menu.hidden = true;
        this.button.setAttribute('aria-expanded', 'false');
        if (focus) this.button.focus({preventScroll: true});
    }

    setDisabled(disabled) {
        this.button.disabled = disabled;
        this.steps.setDisabled(disabled);
    }

    dispose() {
        this.list?.dispose();
        this.owner.resize.unobserve(this.menu);
        this.menu.remove();
    }
}

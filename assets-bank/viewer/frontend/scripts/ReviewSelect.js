import {reviewIcon, bindReviewAction} from './ReviewIcons.js';
import {ReviewChoiceSteps} from './ReviewChoiceSteps.js';
// A source choice owns its value, keyboard navigation and bounded listbox.
export class ReviewSelect {
    constructor(owner, host, label, values, current, change, stepped = false) {
        this.owner = owner;
        this.label = label;
        this.values = values;
        this.current = current;
        this.change = change;
        this.row = document.createElement('div');
        this.row.className = 'header-choice';
        this.button = document.createElement('button');
        this.button.className = 'choice-trigger';
        this.button.type = 'button';
        this.button.setAttribute('role', 'combobox');
        this.button.setAttribute('aria-label', label);
        this.button.setAttribute('aria-haspopup', 'listbox');
        this.button.setAttribute('aria-expanded', 'false');
        this.button.value = current;
        const selected = values.find(([value]) => value === current);
        const name = document.createElement('span');
        name.id = 'choice-value-' + crypto.randomUUID();
        name.textContent = selected?.[1] || current;
        this.button.title = label + ' : ' + name.textContent;
        this.button.setAttribute('aria-describedby', name.id);
        this.button.classList.toggle('proposal-choice', !!selected?.[2]);
        this.button.append(name);
        this.button.insertAdjacentHTML('beforeend', reviewIcon('down'));
        this.row.append(this.button);
        if (stepped) this.steps = new ReviewChoiceSteps(this.row, this.button, label, values, current, index => this.commit(index, false));
        host.append(this.row);
        this.menu = document.createElement('div');
        this.menu.className = 'choice-menu';
        this.menu.id = 'choice-list-' + crypto.randomUUID();
        this.menu.setAttribute('role', 'listbox');
        this.menu.setAttribute('aria-label', label);
        this.menu.tabIndex = -1;
        this.menu.hidden = true;
        this.button.setAttribute('aria-controls', this.menu.id);
        owner.cell.page.host.append(this.menu);
        this.options = values.map(([value, text, proposal], index) => {
            const option = document.createElement('button');
            option.type = 'button';
            option.className = 'choice-option';
            option.classList.toggle('proposal-choice', !!proposal);
            option.setAttribute('role', 'option');
            option.setAttribute('aria-selected', String(value === current));
            option.id = this.menu.id + '-' + index;
            option.tabIndex = -1;
            option.dataset.value = value;
            const name = document.createElement('span');
            name.textContent = text;
            option.append(name);
            const mark = document.createElement('span');
            mark.className = 'choice-mark';
            mark.textContent = value === current ? '✓' : '';
            mark.setAttribute('aria-hidden', 'true');
            option.append(mark);
            bindReviewAction(option, () => this.commit(index));
            this.menu.append(option);
            return option;
        });
        bindReviewAction(this.button, () => this.menu.hidden ? this.open() : this.close(true));
        this.button.addEventListener('keydown', event => this.keydown(event));
        this.menu.addEventListener('keydown', event => this.keydown(event));
        this.menu.addEventListener('focusout', event => {
            if (event.relatedTarget && !this.menu.contains(event.relatedTarget) && event.relatedTarget !== this.button) this.close();
        });
    }

    open(index = this.values.findIndex(([value]) => value === this.current)) {
        if (this.button.disabled || !this.owner.openChoice(this)) return;
        this.menu.hidden = false;
        this.button.setAttribute('aria-expanded', 'true');
        this.owner.positionPanel(this.menu, this.button);
        this.activate(Math.max(0, index));
        this.menu.focus({preventScroll: true});
    }

    activate(index) {
        this.active = index;
        this.options.forEach((option, i) => option.classList.toggle('active', i === index));
        const option = this.options[index];
        this.menu.setAttribute('aria-activedescendant', option.id);
        option.scrollIntoView({block: 'nearest'});
    }

    commit(index, focus = true) {
        if (this.button.disabled || this.owner.cell.page.busy()) return;
        const value = this.values[index][0];
        this.close(focus);
        if (value !== this.current) this.change(value);
    }

    keydown(event) {
        if (this.button.disabled) return;
        const open = !this.menu.hidden;
        if (event.key === 'Escape' && open) {
            event.preventDefault();
            event.stopPropagation();
            this.close(true);
            return;
        }
        if (event.key === 'Tab') {
            if (open) this.close(true);
            return;
        }
        let index;
        if (event.key === 'ArrowDown') index = open ? Math.min(this.values.length - 1, this.active + 1) : this.values.findIndex(([value]) => value === this.current);
        else if (event.key === 'ArrowUp') index = open ? Math.max(0, this.active - 1) : this.values.findIndex(([value]) => value === this.current);
        else if (event.key === 'Home') index = 0;
        else if (event.key === 'End') index = this.values.length - 1;
        else if ((event.key === 'Enter' || event.key === ' ') && open) {
            event.preventDefault();
            this.commit(this.active);
            return;
        } else if (event.key.length === 1 && event.key !== ' ' && !event.ctrlKey && !event.metaKey && !event.altKey) {
            const now = Date.now();
            this.query = (now - (this.queryTime || 0) < 600 ? this.query || '' : '') + event.key.toLocaleLowerCase();
            this.queryTime = now;
            const normalize = text => text.normalize('NFD').replace(/[\u0300-\u036f]/g, '').toLocaleLowerCase();
            index = this.values.findIndex(([, name]) => normalize(name).startsWith(normalize(this.query)));
        }
        if (index === undefined || index < 0) return;
        event.preventDefault();
        if (open) this.activate(index);
        else this.open(index);
    }

    close(focus = false) {
        this.menu.hidden = true;
        this.button.setAttribute('aria-expanded', 'false');
        this.menu.removeAttribute('aria-activedescendant');
        this.query = '';
        if (focus) this.button.focus({preventScroll: true});
    }

    setDisabled(disabled) {
        this.button.disabled = disabled;
        this.steps?.setDisabled(disabled);
    }

    dispose() {
        this.menu.remove();
    }
}

// Choice rails share scoped scrolling and keyboard navigation across media.
export class ChoiceRail {
    static reveal(button, rail) {
        if (!button) return;
        const item = button.getBoundingClientRect(), box = rail.getBoundingClientRect();
        if (item.left < box.left) rail.scrollLeft -= box.left - item.left;
        else if (item.right > box.right) rail.scrollLeft += item.right - box.right;
    }

    static bind(rail) {
        rail.addEventListener('wheel', event => {
            if (event.ctrlKey || Math.abs(event.deltaX) > Math.abs(event.deltaY) || rail.scrollWidth <= rail.clientWidth + 1) return;
            event.preventDefault();
            rail.scrollLeft += event.deltaY * (event.deltaMode === 1 ? 24 : event.deltaMode === 2 ? rail.clientWidth : 1);
        }, {passive: false});
        rail.onkeydown = event => {
            if (!['ArrowLeft', 'ArrowRight', 'Home', 'End'].includes(event.key)) return;
            const buttons = [...rail.querySelectorAll('button')], index = buttons.indexOf(document.activeElement);
            if (index < 0) return;
            event.preventDefault();
            const next = event.key === 'Home' ? 0 : event.key === 'End' ? buttons.length - 1 : Math.max(0, Math.min(buttons.length - 1, index + (event.key === 'ArrowRight' ? 1 : -1)));
            buttons[next].focus({preventScroll: true});
            ChoiceRail.reveal(buttons[next], rail);
        };
    }

    static create(label, options, selected, choose) {
        const row = document.createElement('div');
        row.className = 'shelf-row';
        const heading = document.createElement('div');
        heading.className = 'shelf-row-heading';
        const title = document.createElement('h3');
        title.textContent = label;
        heading.append(title);
        const rail = document.createElement('div');
        rail.className = 'shelf-rail';
        rail.setAttribute('role', 'group');
        rail.setAttribute('aria-label', label);
        for (const option of options) {
            const button = document.createElement('button');
            button.className = 'choice-chip';
            button.dataset.id = option.id;
            button.textContent = option.label;
            button.title = option.label;
            button.setAttribute('aria-pressed', String(option.id === selected));
            button.onclick = () => choose(option.id);
            rail.append(button);
        }
        ChoiceRail.bind(rail);
        row.append(heading, rail);
        return row;
    }
}

import {reviewIcon, bindReviewAction} from './ReviewIcons.js';
// Optional adjacent-choice buttons belong to the select, including its endpoint locks.
export class ReviewChoiceSteps {
    constructor(host, trigger, label, values, current, change) {
        this.index = values.findIndex(([value]) => value === current);
        this.values = values;
        host.classList.add('choice-stepped');
        host.dataset.choice = label;
        host.setAttribute('role', 'group');
        host.setAttribute('aria-label', label + ' : sélection');
        this.buttons = [-1, 1].map(direction => {
            const caption = label + ' : choix ' + (direction < 0 ? 'précédent' : 'suivant');
            const button = document.createElement('button');
            button.type = 'button';
            button.className = 'choice-step';
            button.dataset.step = direction;
            button.setAttribute('aria-label', caption);
            button.title = caption + (values[this.index + direction] ? ' · ' + values[this.index + direction][1] : '');
            button.innerHTML = reviewIcon(direction < 0 ? 'left' : 'right');
            button.hidden = values.length < 2;
            bindReviewAction(button, () => {
                if (button.disabled) return;
                button.focus({preventScroll: true});
                change(this.index + direction);
            });
            if (direction < 0) trigger.before(button);
            else trigger.after(button);
            return button;
        });
        this.setDisabled(false);
    }

    setDisabled(disabled) {
        this.buttons.forEach((button, i) => {
            button.disabled = disabled || this.index < 0 || this.index + (i ? 1 : -1) < 0 || this.index + (i ? 1 : -1) >= this.values.length;
        });
    }
}

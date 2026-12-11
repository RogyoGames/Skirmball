import {reviewIcon} from './ReviewIcons.js';
// The same navigation stays available in every media workspace and comparison.
export class ViewerNavigation {
    static markup(medium) {
        return '<strong class="catalog-brand">' + reviewIcon('mesh') + 'Skirmball – Centre de production</strong>' +
            '<nav class="catalog-media" aria-label="Outils">' + [['sprites', '2D Viewer'], ['audio', 'Audio Bank'], ['levels', 'Level Editor'], ['stadium', 'Stadium'], ['vestiaire', 'Vestiaire'], ['wiki', 'Wiki']]
                .map(([id, label]) => '<button data-medium="' + id + '"' + (id === medium ? ' aria-current="page"' : '') + '>' + label + '</button>').join('') + '</nav>';
    }

    static bind(app, host) {
        for (const button of host.querySelectorAll('.catalog-media [data-medium]')) {
            button.onclick = () => app.show(button.dataset.medium);
        }
    }
}

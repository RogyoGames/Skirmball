const reviewIconPaths = {
    play: 'M7 4v16l13-8Z', pause: 'M8 4v16M16 4v16',
    back: 'M14 4 6 12l8 8M6 12h14', plus: 'M12 5v14M5 12h14',
    audio: 'M3 9h4l5-4v14l-5-4H3ZM16 8a6 6 0 0 1 0 8M19 5a10 10 0 0 1 0 14',
    link: 'M10 7 8 5a4 4 0 0 0-6 6l4 4a4 4 0 0 0 6 0M14 17l2 2a4 4 0 0 0 6-6l-4-4a4 4 0 0 0-6 0M8 8l8 8',
    left: 'm14 6-6 6 6 6', right: 'm10 6 6 6-6 6', down: 'm6 9 6 6 6-6',
    close: 'm6 6 12 12M6 18 18 6', expand: 'M9 4H4v5M15 4h5v5M4 15v5h5M20 15v5h-5',
    panel: 'M3 4h18v16H3zM14 4v16M17 8h1M17 12h1',
    download: 'M12 3v12m-5-5 5 5 5-5M4 16v5h16v-5',
    eye: 'M2 12s4-6 10-6 10 6 10 6-4 6-10 6S2 12 2 12ZM15 12a3 3 0 1 1-6 0 3 3 0 0 1 6 0',
    hidden: 'm3 3 18 18M10 6h2c6 0 10 6 10 6a21 21 0 0 1-4 4M6 7a22 22 0 0 0-4 5s4 6 10 6c1 0 2 0 3-1',
    isolate: 'M9 3H3v6M15 3h6v6M3 15v6h6M21 15v6h-6M8 12h8M12 8v8',
    mesh: 'm12 3 9 5v9l-9 5-9-5V8ZM3 8l9 5 9-5M12 13v9',
    folder: 'M3 7h7l2 2h9v11H3zM3 7V4h7l2 3',
    search: 'M16 10a6 6 0 1 1-12 0 6 6 0 0 1 12 0m-2 4 6 6',
    cursor: 'm5 3 14 10-7 1-4 7Z', pen: 'm4 16-1 5 5-1L21 7l-4-4ZM14 6l4 4',
    ellipse: 'M21 12a9 7 0 1 1-18 0 9 7 0 1 1 18 0', rectangle: 'M4 5h16v14H4Z',
    zoomIn: 'M16 10a6 6 0 1 1-12 0 6 6 0 0 1 12 0m-2 4 6 6M7 10h6M10 7v6',
    zoomOut: 'M16 10a6 6 0 1 1-12 0 6 6 0 0 1 12 0m-2 4 6 6M7 10h6',
    reset: 'M4 10a8 8 0 1 1 1 8M4 4v6h6',
    route: 'M5 4a2 2 0 1 1 0 4 2 2 0 0 1 0-4ZM19 16a2 2 0 1 1 0 4 2 2 0 0 1 0-4ZM5 8v5h14v3',
    ruler: 'm3 16 13-13 5 5L8 21ZM7 12l3 3M11 8l3 3M15 4l3 3',
    lock: 'M5 10h14v11H5zM8 10V6a4 4 0 0 1 8 0v4M12 14v3',
    unlock: 'M5 10h14v11H5zM8 10V6a4 4 0 0 1 8 0M12 14v3',
    person: 'M15 5a3 3 0 1 1-6 0 3 3 0 0 1 6 0M8 10h8l2 7M8 10l-2 7M9 10v11M15 10v11M9 15h6'
};

export function reviewIcon(name) {
    return '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="' + reviewIconPaths[name] + '"/></svg>';
}

export function reviewButton(name, label, classes = '') {
    return '<button class="review-icon ' + classes + '" aria-label="' + label + '" title="' + label + '">' + reviewIcon(name) + '</button>';
}

export function bindReviewAction(button, action) {
    button.onclick = action;
    let tap;
    button.ontouchstart = event => {
        const touch = event.touches.length === 1 && event.touches[0];
        tap = touch ? [touch.clientX, touch.clientY] : null;
    };
    button.ontouchmove = event => {
        const touch = event.touches[0];
        if (!touch || !tap || Math.hypot(touch.clientX - tap[0], touch.clientY - tap[1]) > 12) tap = null;
    };
    button.ontouchcancel = () => { tap = null; };
    button.ontouchend = event => {
        if (tap && !button.disabled) { event.preventDefault(); action(event); }
        tap = null;
    };
}

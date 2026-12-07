// Minimal CDP transport for the isolated browser, never the user's browser session.
export async function browser(port) {
    const target = await (await fetch('http://127.0.0.1:' + port + '/json/new?about:blank', {method: 'PUT'})).json();
    const socket = new WebSocket(target.webSocketDebuggerUrl);
    await new Promise((resolve, reject) => {
        socket.addEventListener('open', resolve, {once: true});
        socket.addEventListener('error', reject, {once: true});
    });
    let next = 0;
    const pending = new Map();
    const errors = [];
    const requests = [];
    const listeners = new Set();
    socket.onmessage = event => {
        const message = JSON.parse(event.data);
        if (message.method) for (const listener of listeners) listener(message);
        if (message.method === 'Runtime.exceptionThrown') errors.push(message.params.exceptionDetails.exception?.description || message.params.exceptionDetails.text);
        if (message.method === 'Network.requestWillBeSent') requests.push(message.params.request);
        if (message.id) {
            const item = pending.get(message.id);
            if (!item) return;
            pending.delete(message.id);
            clearTimeout(item.timer);
            message.error ? item.reject(Error(message.error.message)) : item.resolve(message.result);
        }
    };
    const send = (method, params = {}) => new Promise((resolve, reject) => {
        const id = ++next;
        const timer = setTimeout(() => { pending.delete(id); reject(Error(method + ' timed out')); }, 60000);
        pending.set(id, {resolve, reject, timer});
        socket.send(JSON.stringify({id, method, params}));
    });
    const evaluate = async expression => {
        const response = await send('Runtime.evaluate', {expression, awaitPromise: true, returnByValue: true});
        if (response.exceptionDetails) throw Error(response.exceptionDetails.exception?.description || response.exceptionDetails.text);
        return response.result.value;
    };
    await send('Runtime.enable');
    await send('Page.enable');
    await send('Network.enable');
    return {send, evaluate, errors, requests, onEvent(listener) { listeners.add(listener); return () => listeners.delete(listener); },
        async close() { await fetch('http://127.0.0.1:' + port + '/json/close/' + target.id); socket.close(); }};
}

export async function waitFor(browser, expression, milliseconds = 60000) {
    const end = Date.now() + milliseconds;
    while (Date.now() < end) {
        if (await browser.evaluate(expression)) return;
        if (browser.errors.length) throw Error(browser.errors.join('\n'));
        await new Promise(resolve => setTimeout(resolve, 150));
    }
    throw Error('Browser condition timed out: ' + expression);
}

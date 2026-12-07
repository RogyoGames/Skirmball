// One authenticated connection owns requests and temporary browser media URLs.
export class ViewerApi {
    constructor() { this.media = new Map(); this.images = new Map(); }

    async connect() {
        const response = await fetch('connection.json', {cache: 'no-store'});
        if (!response.ok) throw Error('Connexion indisponible.');
        this.connection = await response.json();
    }

    async request(path, options = {}) {
        if (!this.connection) await this.connect();
        const response = await fetch(this.connection.endpoint + path, {
            cache: 'no-store', credentials: 'omit', signal: AbortSignal.timeout(30000), ...options,
            headers: {Authorization: 'Bearer ' + this.connection.token, ...options.headers}
        });
        if (!response.ok) {
            const body = await response.json().catch(() => ({}));
            const error = Error(body.error || 'Service indisponible (' + response.status + ')');
            error.status = response.status;
            throw error;
        }
        return response;
    }

    async json(path, options) { return (await this.request(path, options)).json(); }

    async write(path, value, method = 'POST') {
        return this.json(path, {method, headers: {'Content-Type': 'application/json'}, body: JSON.stringify(value)});
    }

    async mediaUrl(path) {
        if (!this.media.has(path)) this.media.set(path, this.request(path)
            .then(response => response.blob()).then(blob => URL.createObjectURL(blob))
            .catch(error => { this.media.delete(path); throw error; }));
        return this.media.get(path);
    }

    release() {
        for (const promise of this.media.values()) promise.then(url => URL.revokeObjectURL(url)).catch(() => {});
        this.media.clear();
        this.images.clear();
    }

    image(path) {
        if(this.images.has(path)) {
            const image=this.images.get(path);this.images.delete(path);this.images.set(path,image);return image;
        }
        const promise=(async()=>{const image=new Image();image.src=await this.mediaUrl(path);await image.decode();return image;})();
        this.images.set(path,promise);
        promise.catch(()=>{if(this.images.get(path)===promise)this.images.delete(path);});
        if(this.images.size>8)this.images.delete(this.images.keys().next().value);
        return promise;
    }
}

export function element(tag, className, text) {
    const node = document.createElement(tag);
    if (className) node.className = className;
    if (text !== undefined) node.textContent = text;
    return node;
}

export function option(select, value, label) {
    const node = element('option', '', label);
    node.value = value;
    select.append(node);
}

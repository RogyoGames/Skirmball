export let editorRoot=document;
export function bindRoot(root){editorRoot=root;}
export const by=id=>editorRoot.getElementById(id);
export function options(el,items,selected){
  const list=items.map(i=>Array.isArray(i)?i:[i,i]);el.replaceChildren(...list.map(([id,label])=>new Option(label,id,false,id===selected)));
  return el.value;
}
export function shape(parent,tag,attrs,text){
  const e=document.createElementNS('http://www.w3.org/2000/svg',tag);
  for(const [k,v] of Object.entries(attrs))e.setAttribute(k,v);
  if(text!==undefined)e.textContent=text;parent.append(e);return e;
}

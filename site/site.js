const menu = document.querySelector('.menu'), nav = document.querySelector('nav');
function toggle(open) {
  menu.setAttribute('aria-expanded', String(open));
  nav.classList.toggle('open',open);
}
menu.onclick=()=>toggle(!nav.classList.contains('open'));
document.addEventListener('click',e=>{if(!menu.contains(e.target))toggle(false)});
document.addEventListener('keydown',e=>{if(e.key==='Escape')toggle(false)});
const choices=[...document.querySelectorAll('.choices details')];
const show=i=>{
  document.querySelector('.demo').dataset.mode=i;
  document.getElementById('sample').textContent=['Lake notes','1 live page\n3 unloaded tabs','Ad blocking is on','Private window'][i];
  document.getElementById('address').textContent=['fuji.example','fuji.example','Content filters','Private browsing'][i];
};
show(0);
choices.forEach((d,i)=>d.querySelector('summary').onclick=e=>{
  e.preventDefault();
  choices.forEach(item=>item.open=item===d);
  show(i);
});
document.querySelectorAll('.terminal button').forEach(copy=>{
copy.onclick=async()=>{
  const text=copy.closest('.terminal').querySelector('code');
  try{await navigator.clipboard.writeText(text.textContent);copy.textContent='Copied'}
  catch{const range=document.createRange();range.selectNodeContents(text);const selection=window.getSelection();selection.removeAllRanges();selection.addRange(range);copy.textContent=document.execCommand('copy')?'Copied':'Selected'}
  setTimeout(()=>copy.textContent='Copy',2000);
};
});

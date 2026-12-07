// jukebox_add_form.cpp: the form for adding a track
#include "site/features/jukebox/jukebox_widget.hpp"
#include "site/core/adapters_store.hpp"
#include "site/core/text.hpp"
#include "site/core/html.hpp"
#include "site/ui/assets.hpp"
#include "site/core/http.hpp"
#include "site/features/jukebox/jukebox_script.hpp"
#include "site/features/feed/composer.hpp"

namespace liquidgov::site {

// The "Add a track" input + live search box, shared between the owner's own
// queue and a guest's one-shot request -- identical UI, different POST
// target and different note underneath it.
std::string jukebox_add_form(const std::string& post_target, const std::string& note) {
    return "<div><label>Add a track</label>"
            "<div class=\"row\" style=\"align-items:flex-start\">"
            "<input id=\"jinput\" placeholder=\"Paste a link or type to search\" autocomplete=\"off\" style=\"flex:1\">"
            "<button type=\"button\" id=\"jaddbtn\">Add</button>"
            "</div>"
            "<div id=\"jsresults\" style=\"margin-top:.4rem;display:flex;flex-direction:column;gap:.2rem\"></div>"
            "<p class=\"warn\" id=\"jaerr\" style=\"margin:.3rem 0 0\" hidden></p>"
            "</div>"
            "<p class=\"muted\">"+note+"</p>"
            "<script>(function(){"
            // Restores the scroll position saved by queueUrl()'s reload
            // path below, on the very next load of this same page.
            "var savedY=sessionStorage.getItem('lg_scroll');"
            "if(savedY!==null){sessionStorage.removeItem('lg_scroll');window.scrollTo(0,parseInt(savedY,10)||0);}"
            "var target="+js_string_literal(post_target)+";"
            "var input=document.getElementById('jinput'),out=document.getElementById('jsresults');"
            "var errEl=document.getElementById('jaerr');"
            "var lastTopId=null,timer=null,gen=0;"
            "function esc(s){"
            "var ta=document.createElement('textarea');ta.innerHTML=s;"
            "var d=document.createElement('div');d.textContent=ta.value;return d.innerHTML;"
            "}"
            "function looksLikeUrl(s){return /^https?:\\/\\//i.test(s)||/youtu\\.?be/i.test(s);}"
            // A picked/pasted track used to always window.location=... ,
            // a full navigation that scrolls the page back to the top
            // even though nothing about the layout actually moved -- so
            // this used to try updating #jbplayer's src in place instead
            // of reloading. But #jbplayer on THIS page is the floating
            // widget's own player -- always a <div> here, now that the
            // profile's own embedded iframe is gone -- and setting .src
            // on a div does nothing. Only take that shortcut when
            // #jbplayer is genuinely an <iframe> (the /listen standalone
            // page still embeds one); otherwise a plain reload (with
            // scroll restored, not reset to the top) is the only way the
            // new track actually shows up in this list.
            "function queueUrl(url){"
            "errEl.hidden=true;"
            "fetch(target,{method:'POST',credentials:'same-origin',"
            "headers:{'Content-Type':'application/x-www-form-urlencoded'},"
            "body:'url='+encodeURIComponent(url)}).then(function(r){"
            "var dest=r.url||location.href;"
            "var failed=/[?&]err=/.test(dest);"
            "var player=document.getElementById('jbplayer');"
            "var m=url.match(/[?&]v=([A-Za-z0-9_-]{11})/)||url.match(/youtu\\.be\\/([A-Za-z0-9_-]{11})/);"
            "if(!failed&&player&&player.tagName==='IFRAME'&&m){"
            "player.src='https://www.youtube-nocookie.com/embed/'+m[1]+'?rel=0&enablejsapi=1';"
            "return;"
            "}"
            "sessionStorage.setItem('lg_scroll',String(window.scrollY));"
            "location.reload();"
            "}).catch(function(){"
            "errEl.textContent='Could not reach the server. Try again.';errEl.hidden=false;"
            "});"
            "}"
            "function render(items){"
            "out.innerHTML='';lastTopId=null;"
            "if(!items||!items.length)return;"
            "items.forEach(function(it,idx){"
            "var id=it.id.videoId,title=it.snippet.title,thumb=it.snippet.thumbnails.default.url;"
            "var row=document.createElement('div');row.className='row';"
            "row.style.cssText='align-items:center;cursor:pointer;padding:.3rem;border-radius:var(--rsm)';"
            "row.innerHTML='<img src=\"'+thumb+'\" width=\"60\" height=\"45\" alt=\"\" style=\"border-radius:4px\">"
            "<span style=\"flex:1\">'+esc(title)+'</span>';"
            "row.title='Click to queue this track';"
            "row.addEventListener('click',function(){"
            "queueUrl('https://www.youtube.com/watch?v='+id);"
            "});"
            "out.appendChild(row);"
            "if(idx===0){lastTopId=id;row.style.background='var(--parchment)';}"
            "});"
            "}"
            "function search(term){"
            "if(!term){out.textContent='';return;}"
            "var my=++gen;"
            "out.textContent='Searching...';"
            "fetch('/jukebox/search?q='+encodeURIComponent(term),{credentials:'same-origin'})"
            ".then(function(r){if(!r.ok)throw new Error('http');return r.json();})"
            ".then(function(data){if(my!==gen)return;render(data.items||[]);})"
            ".catch(function(){if(my!==gen)return;out.textContent='Search failed.';});"
            "}"
            "input.addEventListener('input',function(){"
            "var val=input.value.trim();"
            "clearTimeout(timer);"
            "if(!val||looksLikeUrl(val)){out.innerHTML='';lastTopId=null;return;}"
            "timer=setTimeout(function(){search(val);},300);"
            "});"
            "function doQueue(){"
            "var val=input.value.trim();if(!val)return;"
            "if(looksLikeUrl(val))queueUrl(val);"
            "else if(lastTopId)queueUrl('https://www.youtube.com/watch?v='+lastTopId);"
            "else search(val);"
            "}"
            "input.addEventListener('keydown',function(e){if(e.key==='Enter'){e.preventDefault();doQueue();}});"
            "var addBtn=document.getElementById('jaddbtn');"
            "if(addBtn)addBtn.addEventListener('click',doQueue);"
            "})();</script>";
}

}  // namespace liquidgov::site

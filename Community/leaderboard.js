"use strict";
const kind = document.querySelector("#kind");
const period = document.querySelector("#period");
const board = document.querySelector("#board");
const status = document.querySelector("#status");
const receipt = document.querySelector("#receipt");
let refreshVersion=0;
const query = async (url, options) => {
    const response = await fetch(url, options);
    const item = await response.json();
    if (!response.ok) throw new Error(item.error || "Scoreboard unavailable");
    return item;
};
function message(node, value) {
    node.replaceChildren(document.createTextNode(value));
}
function render(rows) {
    if (!rows.length) {
        message(board, "No scores yet. Share a receipt to set the first score.");
        return;
    }
    const table=document.createElement("table");
    const head=table.createTHead().insertRow();
    for (const text of ["Rank", "Marble", "Stages", "Score", "HP", "Time", "Receipt"]) {
        const th=document.createElement("th"); th.scope="col"; th.textContent=text; head.append(th);
    }
    const body=table.createTBody();
    rows.forEach((entry,i)=>{
        const row=body.insertRow();
        for (const value of [i+1, entry.alias, entry.stages, entry.score, (entry.healthTenths/10).toFixed(1), (entry.milliseconds/1000).toFixed(1)+"s"])
            row.insertCell().textContent=value;
        const copy=document.createElement("button"); copy.type="button"; copy.textContent="Copy";
        copy.addEventListener("click",async()=>{
            try { await navigator.clipboard.writeText(entry.code); message(status,"Receipt copied."); }
            catch (_) { receipt.value=entry.code; receipt.select(); message(status,"Receipt ready to copy in the text box."); }
        });
        row.insertCell().append(copy);
    });
    board.replaceChildren(table);
}
async function refresh() {
    const version=++refreshVersion;
    try {
        const selectedKind=kind.value, selectedOffset=Number(period.value);
        const periods = await query("/v1/periods");
        const index = (selectedKind==="W" ? periods.weekly : periods.daily) - selectedOffset;
        const data = await query("/v1/leaderboard?kind="+selectedKind+"&period="+index);
        if(version===refreshVersion) render(data.entries);
    } catch (error) {
        if(version===refreshVersion) message(board,error.message);
    }
}
document.querySelector("#submit").addEventListener("submit",async event=>{
    event.preventDefault();
    try {
        const result=await query("/v1/receipt",{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify({code:receipt.value.trim()})});
        message(status,"Receipt accepted. Scores are self-reported.");
        kind.value=result.kind; period.value="0"; receipt.value="";
        await refresh();
    } catch(error) { message(status,error.message); }
});
kind.addEventListener("change",refresh); period.addEventListener("change",refresh);
document.querySelector("#refresh").addEventListener("click",refresh);
refresh();

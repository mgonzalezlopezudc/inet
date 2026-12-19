// SPDX-License-Identifier: LGPL-3.0-or-later

// Draw a receipt between service endpoints. The arrow appears at acceptance.
// Curvature separates reports on the map and carries no timing information.
function receipt(ctx, from, to, lift, color, opacity, dashed=false) {
    if (!from || !to) return;
    const [x,y]=from, [u,v]=to;
    const cx=(x+u)/2, cy=Math.min(y,v)-2*lift;
    ctx.save();
    ctx.globalAlpha=opacity;
    ctx.beginPath();
    ctx.moveTo(x,y);
    ctx.quadraticCurveTo(cx,cy,u,v);
    ctx.strokeStyle=color;
    ctx.lineWidth=dashed?1.6:2.4;
    if (dashed) ctx.setLineDash([5,4]);
    ctx.stroke();
    ctx.translate(u,v);
    ctx.rotate(Math.atan2(v-cy,u-cx));
    ctx.fillStyle=color;
    ctx.beginPath();
    ctx.moveTo(0,0);
    ctx.lineTo(-10,-4.5);
    ctx.lineTo(-8,0);
    ctx.lineTo(-10,4.5);
    ctx.fill();
    ctx.restore();
}

// Each stop seeks to the logged instant, retaining sub-microsecond differences
// even when two delays round to the same value in the compact label.
function deliveryStops(container, packet, timeUnitMs, seek) {
    container.replaceChildren();
    if (!packet.tree) return;
    for (const [t,name] of [[packet.sent,packet.origin],...packet.deliveries]) {
        const button=document.createElement("button");
        const label=document.createElement("small");
        label.textContent=container.childElementCount===0?"Submitted":"+"+((t-packet.sent)*timeUnitMs).toFixed(4)+" ms";
        button.textContent=name;
        button.append(label);
        button.title="Tree "+packet.tree+" · "+(t*timeUnitMs).toFixed(6)+" ms";
        button.dataset.time=t;
        button.onclick=()=>seek(t,name);
        container.append(button);
    }
}

function highlightStops(container, time) {
    for (const button of container.children)
        button.classList.toggle("arrived",Number(button.dataset.time)<=time);
}

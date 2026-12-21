/* ============================================================================
   DatePip website — label.js
   Revision: 1.0
   Copyright (C) 2026 Sean Reigle
   SPDX-License-Identifier: GPL-3.0-or-later

   Renders the hero label the way the firmware does (Label.cpp): a today label
   (weekday / "Dec 20, 2026") or a use-by label ("Sun Dec 20" / USE BY band /
   "Fri Dec 25" / "+5 days"), using the visitor's own local date. The - and +
   buttons work like the device's Pick a date screen (0 to 90 days). Nothing is
   stored or sent anywhere.

   Revision history (most recent first)
     1.0  2026-12-20  Initial version.
   ========================================================================= */
(function () {
  "use strict";
  var DAYS = ["Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"];
  var MONTHS = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"];
  var MAX_DAYS = 90;

  var root = document.querySelector("[data-label]");
  if (!root) return;
  var el = function (name) { return root.querySelector("[data-" + name + "]"); };
  var minus = document.querySelector("[data-step='-1']");
  var plus = document.querySelector("[data-step='1']");
  var out = document.querySelector("[data-days-out]");
  var days = 0;

  function shortDate(d) { return DAYS[d.getDay()].slice(0, 3) + " " + MONTHS[d.getMonth()] + " " + d.getDate(); }
  function longDate(d) { return MONTHS[d.getMonth()] + " " + d.getDate() + ", " + d.getFullYear(); }

  function render() {
    var today = new Date();
    var isToday = days === 0;
    el("today").hidden = !isToday;
    el("useby").hidden = isToday;
    if (isToday) {
      el("weekday").textContent = DAYS[today.getDay()];
      el("longdate").textContent = longDate(today);
    } else {
      var ub = new Date(today.getFullYear(), today.getMonth(), today.getDate() + days);
      el("short").textContent = shortDate(today);
      el("big").textContent = shortDate(ub);
      el("plus").textContent = "+" + days + (days === 1 ? " day" : " days");
    }
    out.textContent = isToday ? "Today" : "+" + days + (days === 1 ? " day" : " days");
    root.setAttribute("aria-label", isToday
      ? "Label: " + DAYS[today.getDay()] + ", " + longDate(today)
      : "Use-by label: made " + longDate(today) + ", use by " + el("big").textContent);
    minus.disabled = days === 0;
    plus.disabled = days === MAX_DAYS;
  }

  function step(delta) {
    days = Math.max(0, Math.min(MAX_DAYS, days + delta));
    render();
  }
  minus.addEventListener("click", function () { step(-1); });
  plus.addEventListener("click", function () { step(1); });
  render();
})();

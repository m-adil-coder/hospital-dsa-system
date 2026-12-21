const API_URL = window.location.origin.startsWith("http")
    ? window.location.origin
    : "http://localhost:8080";

// Private Hospital Admin Account
const VALID_ACCOUNTS = {
    "hospital@gmail.com": "12341234"
};

document.getElementById("loginForm").addEventListener("submit", function(e) {
    e.preventDefault();
    const user = document.getElementById("loginUser").value.trim().toLowerCase();
    const pass = document.getElementById("loginPass").value;
    const errEl = document.getElementById("loginError");

    if (VALID_ACCOUNTS[user] && VALID_ACCOUNTS[user] === pass) {
        errEl.classList.add("hidden");
        document.getElementById("loginScreen").classList.add("hidden");
        document.getElementById("appLayout").classList.remove("hidden");
        fetchQueues();
    } else {
        errEl.classList.remove("hidden");
    }
});

document.getElementById("logoutBtn").addEventListener("click", () => {
    document.getElementById("appLayout").classList.add("hidden");
    document.getElementById("loginScreen").classList.remove("hidden");
    document.getElementById("loginForm").reset();
});

let currentPrescriptions = [];
let prescriptionIndex = 0;

// Sidebar Page Navigation
const pageTitles = {
    "page-dashboard": "Dashboard Overview",
    "page-register": "Patient Registration",
    "page-queues": "Triage & OPD Queues",
    "page-ward": "Admitted Ward & Prescriptions",
    "page-search": "CNIC Search & Medical Reports",
    "page-ambulance": "Ambulance Shortest Route Finder"
};

document.querySelectorAll(".nav-btn").forEach(btn => {
    btn.addEventListener("click", () => {
        document.querySelectorAll(".nav-btn").forEach(b => b.classList.remove("active"));
        document.querySelectorAll(".page").forEach(p => p.classList.remove("active"));
        btn.classList.add("active");
        const target = btn.getAttribute("data-page");
        document.getElementById(target).classList.add("active");
        document.getElementById("pageTitle").textContent = pageTitles[target] || "MedCore";
    });
});

function showToast(msg, isError = false) {
    const toast = document.getElementById("statusToast");
    toast.textContent = msg;
    toast.className = `toast ${isError ? "err" : "ok"}`;
    setTimeout(() => toast.classList.add("hidden"), 4000);
}

// Live Priority Slider Tag (1-5 scale: 4-5 = Emergency, 1-3 = OPD)
const severitySlider = document.getElementById("severity");
function updateSeverityUI(val) {
    document.getElementById("severityVal").textContent = val;
    const tag = document.getElementById("severityTag");
    if (val >= 4) {
        tag.textContent = "CRITICAL (Emergency)";
        tag.className = "tag crit";
    } else {
        tag.textContent = "OPD";
        tag.className = "tag opd";
    }
}
severitySlider.addEventListener("input", () => updateSeverityUI(Number(severitySlider.value)));

// Condition -> Auto Department & Priority (1-5)
const CONDITION_MAP = {
    "Heart Attack": { dept: "Cardiology", priority: 5 },
    "Cardiac Arrest": { dept: "Cardiology", priority: 5 },
    "Severe Chest Pain": { dept: "Cardiology", priority: 4 },
    "Stroke": { dept: "Emergency", priority: 5 },
    "Head Injury": { dept: "Emergency", priority: 5 },
    "Road Accident": { dept: "Emergency", priority: 5 },
    "Severe Bleeding": { dept: "Emergency", priority: 4 },
    "Breathing Difficulty": { dept: "Emergency", priority: 4 },
    "Bone Fracture": { dept: "Orthopedics", priority: 4 },
    "Joint Dislocation": { dept: "Orthopedics", priority: 3 },
    "High Fever": { dept: "General OPD", priority: 3 },
    "Dengue Fever": { dept: "Emergency", priority: 4 },
    "Fever": { dept: "General OPD", priority: 2 },
    "Flu / Cold": { dept: "General OPD", priority: 1 },
    "Cough": { dept: "General OPD", priority: 1 },
    "Headache / Migraine": { dept: "General OPD", priority: 2 },
    "Stomach Pain": { dept: "General OPD", priority: 2 },
    "Food Poisoning": { dept: "General OPD", priority: 3 },
    "Skin Allergy": { dept: "General OPD", priority: 1 },
    "Routine Checkup": { dept: "General OPD", priority: 1 }
};

document.getElementById("condition").addEventListener("change", function() {
    const info = CONDITION_MAP[this.value];
    if (info) {
        document.getElementById("department").value = info.dept;
        severitySlider.value = info.priority;
        updateSeverityUI(info.priority);
    }
});

async function fetchQueues() {
    const pill = document.getElementById("serverPill");
    try {
        const res = await fetch(`${API_URL}/api/queues`);
        const data = await res.json();

        pill.textContent = "C++ Server Online";
        pill.className = "server-pill online";

        const nextId = data.nextId || 100;
        document.getElementById("kpiNextId").textContent = `#${nextId}`;
        document.getElementById("autoIdBadge").textContent = `Auto ID: #${nextId}`;

        document.getElementById("kpiEmergency").textContent = (data.emergency || []).length;
        document.getElementById("kpiOpd").textContent = (data.opd || []).length;
        document.getElementById("kpiAdmitted").textContent = (data.admitted || []).length;

        const emergencyTable = document.getElementById("emergencyTable");
        const opdTable = document.getElementById("opdTable");
        const admittedTable = document.getElementById("admittedTable");
        const logsList = document.getElementById("recentLogsList");

        emergencyTable.innerHTML = (data.emergency || []).map(p => `
            <tr><td>#${p.id}</td><td>${p.cnic}</td><td>${p.name}</td><td>${p.condition}</td><td><strong>${p.severity}</strong></td></tr>
        `).join("") || `<tr><td colspan="5" class="muted">No emergency patients waiting.</td></tr>`;

        opdTable.innerHTML = (data.opd || []).map(p => `
            <tr><td>#${p.id}</td><td>${p.cnic}</td><td>${p.name}</td><td>${p.condition}</td><td>${p.severity}</td></tr>
        `).join("") || `<tr><td colspan="5" class="muted">No OPD patients waiting.</td></tr>`;

        admittedTable.innerHTML = (data.admitted || []).map(p => `
            <tr>
                <td>#${p.id}</td><td>${p.cnic}</td><td>${p.name}</td><td>${p.department}</td>
                <td><button class="btn danger" onclick="dischargePatient(${p.id})">Discharge</button></td>
            </tr>
        `).join("") || `<tr><td colspan="5" class="muted">No patients currently admitted.</td></tr>`;

        const logs = data.recentLogs || [];
        logsList.innerHTML = logs.length
            ? logs.map(l => `<li><strong>${l.actionType}</strong> — ${l.patientName} (ID #${l.patientId})</li>`).join("")
            : `<li class="muted">No actions recorded yet.</li>`;
    } catch (err) {
        pill.textContent = "Server Offline";
        pill.className = "server-pill";
    }
}

// Auto-format CNIC as XXXXX-XXXXXXX-X (15 chars total)
function formatCNIC(raw) {
    const digits = raw.replace(/\D/g, "").slice(0, 13);
    if (digits.length <= 5) return digits;
    if (digits.length <= 12) return digits.slice(0, 5) + "-" + digits.slice(5);
    return digits.slice(0, 5) + "-" + digits.slice(5, 12) + "-" + digits.slice(12);
}

["cnic", "searchCnic"].forEach(id => {
    const el = document.getElementById(id);
    if (el) {
        el.addEventListener("input", function() {
            this.value = formatCNIC(this.value);
        });
    }
});

document.getElementById("patientForm").addEventListener("submit", async function(e) {
    e.preventDefault();
    const cnicVal = document.getElementById("cnic").value.trim();
    if (!/^\d{5}-\d{7}-\d{1}$/.test(cnicVal)) {
        showToast("Enter correct CNIC number (XXXXX-XXXXXXX-X)", true);
        return;
    }

    const payload = {
        cnic: cnicVal,
        name: document.getElementById("patientName").value.trim(),
        age: Number(document.getElementById("age").value),
        condition: document.getElementById("condition").value.trim(),
        severity: Number(document.getElementById("severity").value),
        department: document.getElementById("department").value,
        billAmount: Number(document.getElementById("billAmount").value)
    };

    const res = await fetch(`${API_URL}/api/patient/add`, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(payload)
    });
    const data = await res.json();
    showToast(data.success ? data.message : data.error, !data.success);
    if (data.success) {
        this.reset();
        document.getElementById("severityVal").textContent = "5";
        document.getElementById("severityTag").textContent = "OPD";
        document.getElementById("severityTag").className = "tag opd";
        fetchQueues();
    }
});

document.getElementById("treatEmergency").addEventListener("click", async () => {
    const res = await fetch(`${API_URL}/api/treat/next`, { method: "POST" });
    const data = await res.json();
    showToast(data.success ? data.message : data.error, !data.success);
    fetchQueues();
});

document.getElementById("treatOPD").addEventListener("click", async () => {
    const res = await fetch(`${API_URL}/api/treat/opd`, { method: "POST" });
    const data = await res.json();
    showToast(data.success ? data.message : data.error, !data.success);
    fetchQueues();
});

async function dischargePatient(id) {
    const res = await fetch(`${API_URL}/api/ward/discharge`, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ id })
    });
    const data = await res.json();
    showToast(data.success ? data.message : data.error, !data.success);
    fetchQueues();
}

document.getElementById("admitForm").addEventListener("submit", async function(e) {
    e.preventDefault();
    const id = Number(document.getElementById("admitPatientId").value);
    const res = await fetch(`${API_URL}/api/ward/admit`, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ id })
    });
    const data = await res.json();
    showToast(data.success ? data.message : data.error, !data.success);
    if (data.success) {
        this.reset();
        fetchQueues();
    }
});

document.getElementById("undoButton").addEventListener("click", async () => {
    const res = await fetch(`${API_URL}/api/undo`, { method: "POST" });
    const data = await res.json();
    showToast(data.success ? data.message : data.error, !data.success);
    fetchQueues();
});

document.getElementById("prescriptionForm").addEventListener("submit", async function(e) {
    e.preventDefault();
    const payload = {
        id: Number(document.getElementById("prescPatientId").value),
        date: document.getElementById("prescDate").value,
        medicine: document.getElementById("prescMed").value.trim(),
        doctorNotes: document.getElementById("prescNotes").value.trim()
    };
    const res = await fetch(`${API_URL}/api/history/add`, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(payload)
    });
    const data = await res.json();
    showToast(data.success ? data.message : data.error, !data.success);
    if (data.success) this.reset();
});

function renderReport() {
    const titleEl = document.getElementById("reportTitle");
    const contentEl = document.getElementById("prescriptionResult");
    if (currentPrescriptions.length === 0) {
        titleEl.textContent = "Medical Reports";
        contentEl.textContent = "No medical reports/prescriptions recorded for this patient yet.";
        return;
    }
    const isLatest = prescriptionIndex === currentPrescriptions.length - 1;
    titleEl.textContent = isLatest
        ? `Current (Latest) Report (${prescriptionIndex + 1} of ${currentPrescriptions.length})`
        : `Past Report (${prescriptionIndex + 1} of ${currentPrescriptions.length})`;
    const r = currentPrescriptions[prescriptionIndex];
    contentEl.innerHTML = `<strong>Date:</strong> ${r.date} &nbsp;|&nbsp; <strong>Medicine:</strong> ${r.medicine}<br><strong>Doctor Notes:</strong> ${r.doctorNotes}`;
}

async function handlePatientSearch(url, emptyMsg) {
    const profileEl = document.getElementById("searchProfile");
    const navEl = document.getElementById("reportNavigator");

    const res = await fetch(url);
    const data = await res.json();

    if (!data.success) {
        profileEl.textContent = data.error || emptyMsg;
        navEl.classList.add("hidden");
        return;
    }

    const p = data.patient;
    profileEl.innerHTML = `
        <strong>ID:</strong> #${p.id} &nbsp;|&nbsp; <strong>CNIC:</strong> ${p.cnic} &nbsp;|&nbsp;
        <strong>Name:</strong> ${p.name} &nbsp;|&nbsp; <strong>Age:</strong> ${p.age}<br>
        <strong>Condition:</strong> ${p.condition} &nbsp;|&nbsp; <strong>Department:</strong> ${p.department} &nbsp;|&nbsp;
        <strong>Bill:</strong> PKR ${p.billAmount}
    `;

    currentPrescriptions = p.prescriptions || [];
    prescriptionIndex = Math.max(0, currentPrescriptions.length - 1);
    navEl.classList.remove("hidden");
    renderReport();
}

document.getElementById("searchButton").addEventListener("click", async () => {
    const cnic = document.getElementById("searchCnic").value.trim();
    if (!cnic) {
        document.getElementById("searchProfile").textContent = "Please enter a CNIC number.";
        return;
    }
    handlePatientSearch(`${API_URL}/api/patient/search?cnic=${encodeURIComponent(cnic)}`, "Patient not found.");
});

document.getElementById("searchIdButton").addEventListener("click", async () => {
    const id = document.getElementById("searchId").value.trim();
    if (!id) {
        document.getElementById("searchProfile").textContent = "Please enter a Patient ID.";
        return;
    }
    handlePatientSearch(`${API_URL}/api/patient/search?id=${encodeURIComponent(id)}`, "Patient not found.");
});

document.getElementById("previousPrescription").addEventListener("click", () => {
    if (prescriptionIndex > 0) {
        prescriptionIndex--;
        renderReport();
    }
});

document.getElementById("nextPrescription").addEventListener("click", () => {
    if (prescriptionIndex < currentPrescriptions.length - 1) {
        prescriptionIndex++;
        renderReport();
    }
});

async function loadSorted(by) {
    const res = await fetch(`${API_URL}/api/patients/sorted?by=${by}`);
    const data = await res.json();
    let list = data.patients || [];
    if (by === "bill" || by === "id") list = list.reverse();
    document.getElementById("sortedTable").innerHTML = list.map(p => `
        <tr><td>#${p.id}</td><td>${p.cnic}</td><td>${p.name}</td><td>${p.age}</td><td>${p.department}</td><td>${p.billAmount}</td></tr>
    `).join("") || `<tr><td colspan="6" class="muted">No patients registered.</td></tr>`;
}

document.getElementById("sortId").addEventListener("click", () => loadSorted("id"));
document.getElementById("sortBill").addEventListener("click", () => loadSorted("bill"));
document.getElementById("sortAge").addEventListener("click", () => loadSorted("age"));

document.getElementById("findRoute").addEventListener("click", async () => {
    const dest = document.getElementById("locationSelect").value;
    const box = document.getElementById("routeResult");
    if (!dest) {
        box.textContent = "Please select a destination.";
        return;
    }
    const res = await fetch(`${API_URL}/api/ambulance/route?destination=${dest}`);
    const data = await res.json();
    if (data.success) {
        box.innerHTML = `
            <strong>Shortest Path:</strong> ${data.pathNames.join(" &rarr; ")}<br>
            <strong>Total Distance:</strong> ${data.totalDistanceKm.toFixed(1)} km
        `;
    } else {
        box.textContent = data.error || "Route not found.";
    }
});

fetchQueues();

// ==================================
// LOAD AND DISPLAY VEHICLE RECORDS
// ==================================

async function loadVehicles() {

    const table = document.getElementById("vehicleTable");

    if (!table) return;

    try {

        const response = await fetch("/vehicles");

        if (!response.ok) {
            throw new Error("Server error: " + response.status);
        }

        const data = await response.json();

        if (!data.vehicles || !Array.isArray(data.vehicles)) {
            throw new Error("Invalid vehicle data received.");
        }

        table.innerHTML = "";

        if (data.vehicles.length === 0) {

            table.innerHTML = `
                <tr>
                    <td colspan="6">No vehicles registered yet.</td>
                </tr>
            `;

            return;
        }

        data.vehicles.forEach(vehicle => {

            const row = document.createElement("tr");

            const values = [
                vehicle.number,
                vehicle.owner,
                vehicle.type,
                vehicle.service,
                vehicle.date,
                "₹" + Number(vehicle.cost).toFixed(2)
            ];

            values.forEach(value => {

                const cell = document.createElement("td");

                cell.textContent = value ?? "";

                row.appendChild(cell);

            });

            table.appendChild(row);

        });

    } catch (error) {

        console.error("Vehicle loading error:", error);

        table.innerHTML = `
            <tr>
                <td colspan="6">
                    Unable to load vehicle records.
                    Please check the server.
                </td>
            </tr>
        `;

    }
}


// ==================================
// SEARCH VEHICLE
// ==================================

document.addEventListener("DOMContentLoaded", function () {

    loadVehicles();

    const searchForm = document.getElementById("searchForm");

    if (!searchForm) return;

    searchForm.addEventListener("submit", async function (event) {

        event.preventDefault();

        const number = document
            .getElementById("vehicleNumber")
            .value.trim();

        const result = document.getElementById("searchResult");

        if (!number) {

            result.textContent = "Please enter a vehicle number.";

            return;
        }

        result.textContent = "Searching...";

        try {

            const response = await fetch(
                "/search?number=" + encodeURIComponent(number)
            );

            const data = await response.text();

            if (!response.ok) {

                result.textContent = data;

                return;
            }

            const details = data.split("\n");

            if (details[0].trim() !== "FOUND") {

                result.textContent = data;

                return;
            }

            result.innerHTML = "";

            const heading = document.createElement("h3");

            heading.textContent = "Vehicle Found Successfully!";

            result.appendChild(heading);

            const labels = [
                "Vehicle Number",
                "Owner Name",
                "Vehicle Type",
                "Service Type",
                "Service Date",
                "Service Cost"
            ];

            details.slice(1, 7).forEach((value, index) => {

                const p = document.createElement("p");

                p.textContent = labels[index] + ": " +
                    (index === 5 ? "₹" + value : value);

                result.appendChild(p);

            });

        } catch (error) {

            console.error("Search error:", error);

            result.textContent = "Unable to connect to server.";

        }

    });

});
// ==========================================
// DELETE VEHICLE
// ==========================================

document.addEventListener("DOMContentLoaded", function () {

    const deleteForm = document.getElementById("deleteForm");

    if (!deleteForm) return;

    deleteForm.addEventListener("submit", async function (event) {

        event.preventDefault();

        const number = document
            .getElementById("deleteVehicleNumber")
            .value.trim();

        const result = document.getElementById("deleteResult");

        if (!number) {
            result.textContent = "Please enter a vehicle number.";
            return;
        }

        // Ask for confirmation

        const confirmDelete = confirm(
            "Are you sure you want to delete vehicle " + number + "?"
        );

        if (!confirmDelete) {
            return;
        }

        result.textContent = "Deleting vehicle...";

        try {

            const response = await fetch("/delete", {

                method: "POST",

                headers: {
                    "Content-Type": "application/x-www-form-urlencoded"
                },

                body: new URLSearchParams({
                    vehicle_number: number
                })

            });

            const data = await response.text();

            if (response.ok) {

                result.textContent =
                    "Vehicle " + number + " deleted successfully!";

                document.getElementById(
                    "deleteVehicleNumber"
                ).value = "";

            } else {

                result.textContent = data.replace(/<[^>]*>/g, " ").trim();

            }

        } catch (error) {

            console.error("Delete error:", error);

            result.textContent =
                "Unable to connect to the server.";

        }

    });

});
// public/js/device-analysis-page.js

const pageTitle = document.getElementById('page-title');
const dataTable = document.getElementById('data-table');
const tableHeaderRow = document.getElementById('table-header-row');
const tableBody = document.getElementById('table-body');
const loadingMessage = document.getElementById('loading-message');

// URL 쿼리 파라미터에서 device_id를 가져오는 함수
function getDeviceIdFromUrl() {
    const params = new URLSearchParams(window.location.search);
    return params.get('device_id');
}

const deviceId = getDeviceIdFromUrl();

if (deviceId) {
    pageTitle.textContent = `장치 분석: ${deviceId}`;
} else {
    pageTitle.textContent = `장치 분석: 장치 ID를 찾을 수 없습니다.`;
    loadingMessage.textContent = '장치 ID가 URL에 없습니다. 장치 선택 페이지에서 다시 시도해주세요.';
    loadingMessage.style.color = 'red';
}

async function fetchAndUpdateDeviceData() {
    if (!deviceId) {
        return; // deviceId가 없으면 데이터를 가져오지 않습니다.
    }

    try {
        loadingMessage.textContent = '데이터를 로드 중입니다...';
        // 특정 device_id에 대한 API 호출
        const response = await fetch(`/api/device-daily-summary/${deviceId}`);
        if (!response.ok) {
            throw new Error(`HTTP error! status: ${response.status}`);
        }
        const data = await response.json();

        loadingMessage.style.display = 'none';

        if (data.length > 0) {
            const headers = Object.keys(data[0]);
            tableHeaderRow.innerHTML = headers.map(header => `<th>${header}</th>`).join('');
        } else {
            tableHeaderRow.innerHTML = `<tr><td colspan="${Object.keys(data[0] || {}).length || 1}">선택된 장치에 대한 데이터가 없습니다.</td></tr>`;
        }

        tableBody.innerHTML = data.map(row => {
            const cells = Object.keys(row).map(key => {
                let value = row[key];
                if (value === null || value === undefined) {
                    value = '';
                }
                return `<td>${value}</td>`;
            });
            return `
                <tr>
                    ${cells.join('')}
                </tr>
            `;
        }).join('');

    } catch (error) {
        console.error('장치 데이터를 가져오고 업데이트하는 중 오류 발생:', error);
        loadingMessage.textContent = `데이터 로드 실패: ${error.message}`;
        loadingMessage.style.color = 'red';
        tableHeaderRow.innerHTML = '';
        tableBody.innerHTML = '';
    }
}

// 페이지 로드 시 즉시 데이터 한 번 가져오기
if (deviceId) {
    fetchAndUpdateDeviceData();
    // 5초마다 데이터를 새로 가져와서 업데이트
    setInterval(fetchAndUpdateDeviceData, 5000);
}
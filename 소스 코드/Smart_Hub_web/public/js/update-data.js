// public/js/update-data.js

const dataTable = document.getElementById('data-table');
const tableHeaderRow = document.getElementById('table-header-row');
const tableBody = document.getElementById('table-body');
const loadingMessage = document.getElementById('loading-message');

// 데이터를 가져와서 테이블을 업데이트하는 함수
async function fetchAndUpdateData() {
    try {
        loadingMessage.textContent = '데이터를 로드 중입니다...'; // 로딩 메시지 표시
        const response = await fetch('/api/device-data'); // 서버의 API 엔드포인트 호출
        if (!response.ok) {
            throw new Error(`HTTP error! status: ${response.status}`);
        }
        const data = await response.json(); // JSON 데이터 파싱

        // 데이터 로드 성공 시 로딩 메시지 숨기기
        loadingMessage.style.display = 'none';

        // 테이블 헤더 생성 (첫 번째 데이터 객체의 키를 사용)
        if (data.length > 0) {
            const headers = Object.keys(data[0]);
            tableHeaderRow.innerHTML = headers.map(header => `<th>${header}</th>`).join('');
        } else {
            tableHeaderRow.innerHTML = ''; // 데이터가 없으면 헤더도 비움
        }


        // 테이블 바디(데이터) 생성
        tableBody.innerHTML = data.map(row => {
            return `
                <tr>
                    ${Object.values(row).map(value => `<td>${value}</td>`).join('')}
                </tr>
            `;
        }).join('');

    } catch (error) {
        console.error('데이터를 가져오고 업데이트하는 중 오류 발생:', error);
        loadingMessage.textContent = `데이터 로드 실패: ${error.message}`; // 에러 메시지 표시
        loadingMessage.style.color = 'red';
        tableHeaderRow.innerHTML = ''; // 오류 발생 시 테이블 비우기
        tableBody.innerHTML = '';
    }
}

// 페이지 로드 시 즉시 데이터 한 번 가져오기
fetchAndUpdateData();

// 5초(5000ms)마다 데이터를 새로 가져와서 업데이트
setInterval(fetchAndUpdateData, 5000); // 여기서 5000은 5초를 의미합니다. 필요에 따라 조절하세요.
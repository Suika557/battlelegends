// Small pure helpers shared by the browser app and Node tests.
export function paginate(items, page, pageSize = 20) {
    const pages = Math.max(1, Math.ceil(items.length / pageSize));
    const current = Number.isInteger(page) ? Math.max(0, Math.min(pages - 1, page)) : 0;
    return {
        items: items.slice(current * pageSize, current * pageSize + pageSize),
        page: current,
        pages,
        total: items.length
    };
}

export function signed(value) {
    return (value > 0 ? '+' : '') + value;
}

export function formatTime(iso) {
    const time = new Date(iso);
    return Number.isNaN(time.getTime()) ? iso : time.toLocaleString('zh-CN');
}

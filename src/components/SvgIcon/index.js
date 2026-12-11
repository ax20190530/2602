export default function importAllSvgIcons() {
    try {
        const request = require.context('@/assets/icons', false, /\.svg$/)
        request.keys().forEach(request)
    } catch (err) {
        console.log(err)
    }
}
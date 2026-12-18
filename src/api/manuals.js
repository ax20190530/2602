import { request } from './http'

export function listManuals() {
  return request({ url: '/manuals' })
}

export function uploadManual(file) {
  const formData = new FormData()
  formData.append('file', file)
  return request({ url: '/manuals', method: 'post', data: formData })
}

export function askManual(id, question) {
  return request({
    url: `/manuals/${id}/ask`,
    method: 'post',
    params: { question },
  })
}

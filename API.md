# Reminders service API

## End points

### Create new reminder
```
POST   /api/v1/reminders
```
> This call, at this point, will include MD5 hash of reminder password, if any
#### Response:
- 201 - Reminder created with success, with `Location` header containing created reminder URI
- 400 - Reminder failed to create due to bad input
- 500 - Reminder failed to create due to database error
#### Payload example

```
{
  "name": "CWJobs2",
  "type": "Work",
  "login": "gmailWork",
  "md5": "",
  "hint": "V*BC2",
  "description": "CWJobs Recruitment 2"
}
```

### Retrieve reminder
```
GET    /api/v1/reminders?FILTER
GET    /api/v1/reminders/{id}
```
Where **FILTER**
`column=COLUMN&op=OPERATION&value=VALUE`
- **COLUMN** - one of Reminder fields
- **OPERATION** - either **like** or **equal**
> No MD5 will be returned in payload, `hasPassword` flag will be returned instead
#### Response:
- 200 - Reminders retrieved with success
- 404 - Reminder was not found **only relevant** for `/api/v1/reminders/{id}` call
- 500 - Reminders failed to retrieve due to database error

#### Respose example:
```
[
  {
  "id": 17,
  "name": "CWJobs",
  "type": "Work",
  "login": "gmailWork",
  "hasPassword": true,
  "hint": "V*BC",
  "description": "CWJobs Recruitment"
  },
  {
  "id": 18,
  "name": "GoDaddy",
  "type": "Home",
  "login": "123456789",
  "hasPassword": false,
  "hint": "V*G0D",
  "description": "My world known domain"
  }
]
```



### Replace entire reminder record
```
PUT    /api/v1/reminders/{id}
```
Payload - complete reminder payload
> This call, at this point, might include MD5 hash of reminder password, if any

#### Response:
- 200 - Reminder updated with success
- 400 - Reminder failed to update due to bad input
- 404 - Reminder was not found
- 500 - Reminder failed to update due to database error

### Update reminder
```
PATCH  /api/v1/reminders/{id}
```
Payload - JSON of fields to be updated
> This call, at this point, might include MD5 hash of reminder password, if any

#### Response:
- 200 - Reminder updated with success
- 400 - Reminder failed to update due to bad input
- 404 - Reminder was not found
- 500 - Reminder failed to update due to database error

### Delete reminder
```
DELETE /api/v1/reminders/{id}
```
#### Response:
- 204 - Reminder deleted with success
- 400 - Reminder failed to delete due to bad input
- 404 - Reminder was not found
- 500 - Reminder failed to delete due to database error

### Password hash correctness check
```
POST   /api/v1/reminders/{id}/check
```
Payload Json with password to check
```
{
  "password": "..."
}
```
#### Response:
- 200 - Check took place with success, result in response payload
- 404 - Check did not happened because such ID does not exist
- 500 - Check did not happened because of database error
#### Response payload:
```
{
  "match": true|false
}
```

### Error response example
```
{
  "errors": [
    "Field does not exist",
    "Cannot complete update operation"
  ]
}
```

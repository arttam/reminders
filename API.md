# Reminders service API

## End points

### Create new reminder
```
POST   /api/v1/reminders
```
> This call, at this point, will include password in plain text, it will be hashed on server side
>
> Minimal set of fields needed: `name`, `login`, `hint`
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
  "password": "to-be-addressed",
  "hint": "JobsHint",
  "details": "CWJobs Recruitment 2"
}
```

### Retrieve reminder
```
GET    /api/v1/reminders?FILTER
GET    /api/v1/reminders/{id}
```
Where **FILTER**
`column=COLUMN&op=OPERATION&value=VALUE`
- **COLUMN** - one of editable Reminder fields (name, type, login, hint, details)
- **OPERATION** - either **like** or **equal**
> No MD5 will be returned in payload, `hasPassword` flag will be returned instead
#### Response:
- 200 - Reminders retrieved with success
- 400 - Reminder failed to retrieve due to bad input
- 404 - Reminder was not found **only relevant** for `/api/v1/reminders/{id}` call
- 500 - Reminders failed to retrieve due to database error

#### Response example:
```
[
  {
  "id": 17,
  "name": "CWJobs",
  "type": "Work",
  "login": "gmailWork",
  "hasPassword": true,
  "hint": "JobsHint",
  "details": "CWJobs Recruitment"
  },
  {
  "id": 18,
  "name": "GoDaddy",
  "type": "Home",
  "login": "123456789",
  "hasPassword": false,
  "hint": "DaddysHint",
  "details": "My world known domain"
  }
]
```
> Please note `/api/v1/reminders/{id}` would return single reminder, not array of them


### Replace entire reminder record
```
PUT    /api/v1/reminders/{id}
```
Payload - complete reminder payload
> This call, at this point, may include password, which will be hashed on server side
>
> If password not included, existing hash will be cleared out
>
> id field already specified in URI, so, if provided - will be ignored

#### Response:
- 204 - Reminder updated with success
- 400 - Reminder failed to update due to bad input
- 404 - Reminder was not found
- 500 - Reminder failed to update due to database error

### Update reminder
```
PATCH  /api/v1/reminders/{id}
```
Payload - JSON of fields to be updated
> This call, at this point, might include password, which will be hashed on server side
>
> id field already specified in URI, so, if provided - will be ignored

#### Response:
- 204 - Reminder updated with success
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
- 400 - Check failed due to bad input
- 404 - Check did not happen because such ID does not exist
- 500 - Check did not happen because of database error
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
